// The uniform ring: the per-frame-slot buffers the translated interface's constant slices are
// written into, one set-1 descriptor per chunk, a dynamic offset per draw.
#include "Engine/Source/Gx/CGxDeviceVulkan/Vulkan/Pipelines/Internal.hpp"
#include "Engine/Source/Base/TurnCosts.h"

#include <cstring>
#include <new>

namespace
{
    using namespace gxvk::vk::pipelines::detail;

    /// A chunk of the ring: a mapped uniform buffer and its set-1 descriptor over the whole buffer
    /// with the larger slice class as the range; the per-draw dynamic offset selects the slice.
    bool CreateChunk(SlotSets& ss)
    {
        TurnCosts::Scope timer(TurnCosts::Uniform);
        if (ss.regsCount >= kMaxRegsChunks) return false;
        const loader::Device& d = *s.dapi;
        memory::Buffer& b = ss.regs[ss.regsCount];
        if (!memory::CreateBuffer(kRegsChunkBytes, VK_BUFFER_USAGE_UNIFORM_BUFFER_BIT, memory::Where::Stream, b) || !b.block.mapped)
        {
            memory::DestroyBuffer(b);
            if (!s.warnedRegs)
            {
                s.warnedRegs = true;
                Write(Error, "vulkan: pipelines: no host-visible uniform chunk of %u KiB; draws of the translated shaders are skipped (logged once)", kRegsChunkBytes / 1024);
            }
            return false;
        }
        // Every shader-visible byte is initialized on first use. Avoid
        // zeroing 4 MiB of mapped memory in the middle of a camera turn.

        VkDescriptorSetAllocateInfo alloc = {};
        alloc.sType              = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_ALLOCATE_INFO;
        alloc.descriptorPool     = s.regsPool;
        alloc.descriptorSetCount = 1;
        alloc.pSetLayouts        = &s.regsLayout;
        VkDescriptorSet set = VK_NULL_HANDLE;
        const VkResult r = d.AllocateDescriptorSets(s.device, &alloc, &set);
        if (r != VK_SUCCESS)
        {
            memory::DestroyBuffer(b);
            if (!s.warnedRegs)
            {
                s.warnedRegs = true;
                Write(Error, "vulkan: pipelines: vkAllocateDescriptorSets (set 1) failed: %s (logged once)", ResultName(r));
            }
            return false;
        }
        VkDescriptorBufferInfo info = {};
        info.buffer = b.handle;
        info.offset = 0;
        info.range  = kSliceBytesMax;
        VkWriteDescriptorSet write = {};
        write.sType           = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET;
        write.dstSet          = set;
        write.dstBinding      = 0;
        write.descriptorCount = 1;
        write.descriptorType  = VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER_DYNAMIC;
        write.pBufferInfo     = &info;
        d.UpdateDescriptorSets(s.device, 1, &write, 0, nullptr);

        ss.regsSet[ss.regsCount] = set;
        ++ss.regsCount;
        Write(Debug, "vulkan: pipelines: uniform ring chunk #%u (%u KiB) made for a frame slot", ss.regsCount, kRegsChunkBytes / 1024);
        return true;
    }
}

namespace gxvk::vk::pipelines::detail
{
    /**
     * One uniform slice for a draw of the translated family: p[16] from the pixel register file,
     * misc, then v[rows] from the vertex register file, written at the next aligned offset of the
     * slot's ring (the ring is rewound when a new frame opens on the slot: its last frame has
     * completed). A slice identical to the one written just before is bound again rather than
     * written.
     *
     * @param VkDescriptorSet& set : receives the chunk's set-1 descriptor
     * @param uint32& offset : receives the dynamic offset of the slice
     * @return bool ok : false when the ring is exhausted or could not be made (counted)
     */
    bool RegsSlice(uint32_t slot, uint64_t serial, const Draw& draw, VkDescriptorSet& set, uint32_t& offset)
    {
        if (slot >= frame::kFramesInFlight || !draw.vertexRegs || !draw.pixelRegs) return false;
        SlotSets& ss = s.slots[slot];
        const uint32_t extra = draw.pixelExtra && draw.pixelExtraRows ? (draw.pixelExtraRows < kPixelExtraRows ? draw.pixelExtraRows : kPixelExtraRows) : 0;
        // Extended pixel constants sit after the large class, so a draw that has them reads at most that many vertex rows.
        const uint32_t rows  = draw.vertexRows == kVertexRowsXL && !extra ? kVertexRowsXL
            : draw.vertexRows == kVertexRowsSmall ? kVertexRowsSmall : kVertexRowsLarge;
        const uint32_t bytes = extra ? kSliceExtraOffset + extra * 16 : kSliceHeadBytes + rows * 16;

        if (ss.regsSerial != serial)
        {
            if (ss.regsUsed > ss.peakUsed) ss.peakUsed = ss.regsUsed;
            ss.regsSerial     = serial;
            ss.regsUsed       = 0;
            ss.normal = ss.xl = {};
            ss.lastSliceBytes = 0;
            ss.lastSliceSet   = VK_NULL_HANDLE;
        }

        // Compared against the last slice straight from the register files, then written once: building it in a stack
        // buffer first made this 5% of the whole client over Suramar.
        uint8_t* const last = ss.lastSlice;
        const uint32_t vertexEnd = kSliceHeadBytes + rows * 16;
        const bool tracked = rows == kVertexRowsXL && draw.versions;
        const unsigned firstSegment = s.finePalette ? 0u : 2u;
        const uint32_t prefix = tracked ? PaletteVersions::starts[firstSegment] : rows;
        const auto& versions = ss.lastStamp;
        const bool sameTail = !tracked || (versions.owner == draw.versions &&
            std::memcmp(versions.versions.value, draw.versions->value, sizeof versions.versions.value) == 0);
        if (ss.lastSliceSet != VK_NULL_HANDLE && ss.lastSliceBytes == bytes
            && std::memcmp(last, draw.pixelRegs, kPixelRows * 16) == 0
            && std::memcmp(last + kPixelRows * 16, draw.misc, 16) == 0
            && sameTail && versions.owner == (tracked ? draw.versions : nullptr)
            && std::memcmp(last + kSliceHeadBytes, draw.vertexRegs, prefix * 16) == 0
            && (!extra || std::memcmp(last + kSliceExtraOffset, draw.pixelExtra, extra * 16) == 0))
        {
            set    = ss.lastSliceSet;
            offset = ss.lastSliceOffset;
            ++s.stats.regsReused;
            return true;
        }

        ss.lastSliceSet = VK_NULL_HANDLE; // stale until this slice is placed
        std::memcpy(last, draw.pixelRegs, kPixelRows * 16);
        std::memcpy(last + kPixelRows * 16, draw.misc, 16);
        std::memcpy(last + kSliceHeadBytes, draw.vertexRegs, prefix * 16);
        ss.lastStamp.owner = tracked ? draw.versions : nullptr;
        if (tracked) ss.lastStamp.versions = *draw.versions;
        if (extra)
        {
            // The unused vertex rows stay zero: the shader may read them.
            std::memset(last + vertexEnd, 0, kSliceExtraOffset - vertexEnd);
            std::memcpy(last + kSliceExtraOffset, draw.pixelExtra, extra * 16);
        }
        const uint8_t* const slice = last;

        // The slice at the next aligned offset of the current chunk; the next chunk when it does
        // not fit (the descriptor's range must stay inside the buffer, so the larger class bounds
        // the fit whatever the slice's own size).
        auto& cursor = tracked ? ss.xl : ss.normal;
        while (true)
        {
            if (cursor.chunk)
            {
                const uint32_t at = (cursor.next + s.regsAlign - 1) / s.regsAlign * s.regsAlign;
                if (at + kSliceBytesMax <= kRegsChunkBytes)
                {
                    const unsigned index = cursor.chunk - 1;
                    memory::Buffer& b = ss.regs[index];
                    auto* dst = static_cast<uint8_t*>(b.block.mapped) + at;
                    if (tracked) {
                        const auto head = kSliceHeadBytes + prefix * 16;
                        std::memcpy(dst, slice, head);
                        auto* table = ss.stamps[index];
                        auto* stamp = table ? &table[at / kSliceBytesXL] : nullptr;
                        for (unsigned i = firstSegment; i < PaletteVersions::segments; ++i) {
                            const unsigned first = PaletteVersions::starts[i];
                            const unsigned length = (PaletteVersions::starts[i+1] - first) * 16;
                            if (stamp && stamp->owner == draw.versions &&
                                stamp->versions.value[i] == draw.versions->value[i])
                                s.stats.regsSaved += length;
                            else
                                std::memcpy(dst + kSliceHeadBytes + first * 16, draw.vertexRegs + first * 4, length);
                        }
                        if (stamp) *stamp = ss.lastStamp;
                    } else {
                        std::memcpy(dst, slice, bytes);
                    }
                    memory::FlushHost(b.block);
                    cursor.next = at + bytes;
                    set    = ss.regsSet[index];
                    offset = at;
                    break;
                    break;
                }
            }
            if (ss.regsUsed == ss.regsCount && !CreateChunk(ss))
            {
                if (!s.stats.regsFull)
                    Write(Warn, "vulkan: pipelines: a frame filled %u uniform chunks; further draws are skipped (logged once)", kMaxRegsChunks);
                ++s.stats.regsFull;
                return false;
            }
            auto& table = ss.stamps[ss.regsUsed];
            if (tracked && !table)
                table = new (std::nothrow) SlotSets::Stamp[kRegsChunkBytes / kSliceBytesXL];
            if (!tracked && table) {
                delete[] table;
                table = nullptr;
            }
            cursor.chunk = ++ss.regsUsed;
            cursor.next = 0;
        }

        ss.lastSliceBytes  = bytes;
        ss.lastSliceSet    = set;
        ss.lastSliceOffset = offset;
        ++s.stats.regsSlices;
        s.stats.regsBytes += bytes;
        return true;
    }

    /// Every chunk of a slot's ring; the caller has made the device idle. The sets go with the pool.
    void DestroyRegs(SlotSets& ss)
    {
        for (uint32_t i = 0; i < ss.regsCount; ++i)
        {
            delete[] ss.stamps[i];
            ss.stamps[i] = nullptr;
            memory::DestroyBuffer(ss.regs[i]);
            ss.regsSet[i] = VK_NULL_HANDLE;
        }
        ss.peakUsed = 0;
        ss.reserveFailed = false;
        ss.regsCount  = 0;
        ss.regsUsed   = 0;
        ss.normal = ss.xl = {};
    }
}

namespace gxvk::vk::pipelines
{
    void ReserveUniforms(uint32_t slot)
    {
        using namespace detail;
        if (!s.ready || slot >= frame::kFramesInFlight) return;
        auto& ss = s.slots[slot];
        // Dense views can more than double uniform use on the first turn.
        // Grow one 4 MiB chunk per restored frame within the same 48-chunk
        // ceiling. Smaller scenes retain the existing reserve policy.
        const auto spare = ss.peakUsed >= 12 ? 24u : 12u;
        if (ss.reserveFailed || ss.peakUsed < 8 || ss.regsCount >= 48 ||
            ss.regsCount >= ss.peakUsed + spare) return;
        if (!CreateChunk(ss)) ss.reserveFailed = true;
    }
}
