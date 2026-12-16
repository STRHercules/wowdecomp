// The graphics pipelines a draw binds: the module's life and the record of one draw.
#include "Engine/Source/Gx/CGxDeviceVulkan/Vulkan/Pipelines/Internal.hpp"
#include "Engine/Source/Gx/RigidDepth.h"

#include <cstring>
#include <new>
#include <thread>
#include <atomic>
#include <system_error>
#include "Engine/Source/Gx/GxRecording.h"

namespace gxvk::vk::pipelines::detail
{
    State s;
}

using namespace gxvk::vk::pipelines::detail;

namespace
{
    /// The set-0 images of a draw for a layout: the draw's texture at each slot of the mask, or the
    /// white image of the slot's kind when the draw has none there. False when a texture is bound
    /// of the other kind (a 2D image under a cube sampler or the reverse), which the module cannot
    /// sample.
    bool StageImages(const Draw& draw, const LayoutEntry& layout, uint32_t cubeMask, Texture* out)
    {
        for (uint32_t slot : gxvk::vk::pipelines::Samplers(layout.mask))
        {
            const bool wantCube = (cubeMask & (1u << slot)) != 0;
            if ((draw.textureMask & (1u << slot)) && draw.textures[slot].view != VK_NULL_HANDLE)
            {
                if (draw.textures[slot].cube != wantCube)
                {
                    if (!s.stats.cubeMismatch)
                        Write(Warn, "vulkan: pipelines: sampler %u of %s expects %s but the bound image is %s; draw skipped (first mismatch)",
                              slot, draw.fragmentRecord ? manifest::FirstName(*draw.fragmentRecord) : "fixed function",
                              wantCube ? "cube" : "2D", draw.textures[slot].cube ? "cube" : "2D");
                    return false;
                }
                out[slot] = draw.textures[slot];
                continue;
            }
            const texture::Image* white = White(wantCube);
            if (!white) return false;
            out[slot].view       = white->view;
            out[slot].imageId    = white->id;
            out[slot].samplerKey = kWhiteSamplerKey;
            out[slot].cube       = wantCube;
        }
        return true;
    }

    template<class Packet>
    void Emit(VkCommandBuffer cmd, uint64_t serial, VkPipeline pipeline, VkPipelineLayout layout,
              VkDescriptorSet set0, VkDescriptorSet set1, uint32_t offset1, bool needsPush, uint32_t base, const Packet& draw)
    {
        const auto& d = *s.dapi;
        Bound& b = s.bound;
        if (b.cmd != cmd || b.serial != serial)
        {
            b        = Bound();
            b.cmd    = cmd;
            b.serial = serial;
        }

        if (b.pipeline != pipeline)
        {
            d.CmdBindPipeline(cmd, VK_PIPELINE_BIND_POINT_GRAPHICS, pipeline);
            b.pipeline = pipeline;
        }

        // A layout change makes every bound set and the push range stale.
        if (b.layout != layout)
        {
            b.layout = layout;
            b.set0   = VK_NULL_HANDLE;
            b.set1   = VK_NULL_HANDLE;
            b.have1  = false;
            b.pushed = false;
        }
        if (b.set0 != set0)
        {
            d.CmdBindDescriptorSets(cmd, VK_PIPELINE_BIND_POINT_GRAPHICS, layout, 0, 1, &set0, 0, nullptr);
            b.set0 = set0;
        }
        if (set1 != VK_NULL_HANDLE && (!b.have1 || b.set1 != set1 || b.offset1 != offset1))
        {
            d.CmdBindDescriptorSets(cmd, VK_PIPELINE_BIND_POINT_GRAPHICS, layout, 1, 1, &set1, 1, &offset1);
            b.set1    = set1;
            b.offset1 = offset1;
            b.have1   = true;
        }

        VkBuffer     vbs[kMaxStreams + 1];
        VkDeviceSize offsets[kMaxStreams + 1];
        uint32_t     vbCount = draw.streamCount;
        for (uint32_t i = 0; i < draw.streamCount; ++i)
        {
            vbs[i]     = draw.streams[i].buffer;
            offsets[i] = draw.streams[i].offset;
        }
        if (base) offsets[0] -= VkDeviceSize(base) * draw.streams[0].stride;
        if (draw.rigidInstances > 1)
        {
            vbs[vbCount] = s.constant.handle;
            offsets[vbCount++] = kRigidOffset;
        }
        // The constant stream rides along at binding streamCount whenever a pipeline of this layout
        // may read it; a pipeline that declares no such binding ignores the extra buffer.
        vbs[vbCount]     = s.constant.handle;
        offsets[vbCount] = 0;
        ++vbCount;
        bool same = b.vbCount == vbCount;
        for (uint32_t i = 0; same && i < vbCount; ++i) same = b.vbs[i] == vbs[i] && b.offsets[i] == offsets[i];
        if (!same)
        {
            d.CmdBindVertexBuffers(cmd, 0, vbCount, vbs, offsets);
            b.vbCount = vbCount;
            for (uint32_t i = 0; i < vbCount; ++i)
            {
                b.vbs[i]     = vbs[i];
                b.offsets[i] = offsets[i];
            }
        }

        if (!b.placed || std::memcmp(&b.viewport, &draw.viewport, sizeof draw.viewport) != 0)
        {
            d.CmdSetViewport(cmd, 0, 1, &draw.viewport);
            b.viewport = draw.viewport;
        }
        if (!b.placed || std::memcmp(&b.scissor, &draw.scissor, sizeof draw.scissor) != 0)
        {
            d.CmdSetScissor(cmd, 0, 1, &draw.scissor);
            b.scissor = draw.scissor;
        }
        b.placed = true;

        if (!b.biasSet || b.depthBias != draw.depthBias)
        {
            d.CmdSetDepthBias(cmd, draw.depthBias, 0.0f, 0.0f);
            b.depthBias = draw.depthBias;
            b.biasSet   = true;
        }
        if (!b.blendSet || std::memcmp(b.blendConstant, draw.blendConstant, sizeof draw.blendConstant) != 0)
        {
            d.CmdSetBlendConstants(cmd, draw.blendConstant);
            std::memcpy(b.blendConstant, draw.blendConstant, sizeof b.blendConstant);
            b.blendSet = true;
        }

        if (needsPush) {
            float push[kPushBytes / sizeof(float)];
            std::memcpy(push, draw.xform, sizeof draw.xform);
            std::memcpy(push + 16, draw.params, sizeof draw.params);
            std::memcpy(push + 20, draw.tex, sizeof draw.tex);
            if (!b.pushed || std::memcmp(b.push, push, sizeof push) != 0)
            {
                d.CmdPushConstants(cmd, layout, VK_SHADER_STAGE_VERTEX_BIT | VK_SHADER_STAGE_FRAGMENT_BIT, 0, kPushBytes, push);
                std::memcpy(b.push, push, sizeof push);
                b.pushed = true;
            }
        }

        if (draw.indexed)
        {
            if (b.ib != draw.indexBuffer)
            {
                d.CmdBindIndexBuffer(cmd, draw.indexBuffer, 0, VK_INDEX_TYPE_UINT16);
                b.ib = draw.indexBuffer;
            }
            d.CmdDrawIndexed(cmd, draw.count, draw.rigidInstances, draw.firstIndex, draw.vertexOffset + int32_t(base), 0);
        }
        else
        {
            d.CmdDraw(cmd, draw.count, 1, 0, 0);
        }
    }

    // Snapshot only data consumed by vkCmd*. No pointers into the caller's
    // register files, shader records, engine objects or transient draw storage.
    struct Command {
        VkCommandBuffer cmd;
        uint64_t serial;
        VkPipeline pipeline;
        VkPipelineLayout layout;
        VkDescriptorSet set0, set1;
        uint32_t offset1, base;
        bool indexed, needsPush;
        VkBuffer indexBuffer;
        uint32_t count, firstIndex, rigidInstances, streamCount;
        int32_t vertexOffset;
        gxvk::vk::pipelines::Stream streams[kMaxStreams];
        VkViewport viewport;
        VkRect2D scissor;
        float depthBias, blendConstant[4], xform[16], params[4], tex[12];
    };

    // Single producer and single consumer. Publish in groups, leaving the worker
    // exclusive access to the command pool and bound state until Drain returns.
    class Recorder {
        static constexpr uint64_t Capacity = 512, Group = 32, Stop = UINT64_MAX;
        Command commands[Capacity];
        alignas(64) std::atomic<uint64_t> published{0};
        alignas(64) std::atomic<uint64_t> completed{0};
        alignas(64) uint64_t written = 0;
        std::thread worker;
        bool failed = false;

        void Run() {
            uint64_t read = 0;
            for (;;) {
                const auto end = published.load(std::memory_order_acquire);
                if (end == Stop) return;
                if (end == read) {
                    published.wait(read, std::memory_order_acquire);
                    continue;
                }
                while (read < end) {
                    const Command& c = commands[read++ % Capacity];
                    Emit(c.cmd, c.serial, c.pipeline, c.layout, c.set0, c.set1, c.offset1, c.needsPush, c.base, c);
                }
                completed.store(read, std::memory_order_release);
                completed.notify_one();
            }
        }

        void Publish() {
            published.store(written, std::memory_order_release);
            published.notify_one();
        }

        void WaitUntil(uint64_t goal) {
            for (;;) {
                auto done = completed.load(std::memory_order_acquire);
                if (done >= goal) return;
                completed.wait(done, std::memory_order_acquire);
            }
        }

    public:
        bool active = false;
        bool Start() {
            if (!worker.joinable() && !failed) {
                try { worker = std::thread([this] { Run(); }); }
                catch (const std::system_error&) { failed = true; }
            }
            return worker.joinable();
        }

        void Enqueue(VkCommandBuffer cmd, uint64_t serial, VkPipeline pipeline, VkPipelineLayout layout,
                     VkDescriptorSet set0, VkDescriptorSet set1, uint32_t offset1, bool needsPush, uint32_t base, const Draw& d) {
            if (written >= Capacity && written % Group == 0) WaitUntil(written - Capacity + Group);
            Command& c = commands[written % Capacity];
            c.cmd = cmd;
            c.serial = serial;
            c.pipeline = pipeline;
            c.layout = layout;
            c.set0 = set0;
            c.set1 = set1;
            c.offset1 = offset1;
            c.base = base;
            c.needsPush = needsPush;
            c.indexed = d.indexed;
            c.indexBuffer = d.indexBuffer;
            c.count = d.count;
            c.firstIndex = d.firstIndex;
            c.vertexOffset = d.vertexOffset;
            c.rigidInstances = d.rigidInstances;
            c.streamCount = d.streamCount;
            std::memcpy(c.streams, d.streams, d.streamCount * sizeof(d.streams[0]));
            c.viewport = d.viewport;
            c.scissor = d.scissor;
            c.depthBias = d.depthBias;
            std::memcpy(c.blendConstant, d.blendConstant, sizeof c.blendConstant);
            if (needsPush) {
                std::memcpy(c.xform, d.xform, sizeof c.xform);
                std::memcpy(c.params, d.params, sizeof c.params);
                std::memcpy(c.tex, d.tex, sizeof c.tex);
            }
            ++GxRecording::queued;
            if (++written % Group == 0) Publish();
        }

        void Flush() {
            if (!active) return;
            if (published.load(std::memory_order_relaxed) != written) Publish();
            WaitUntil(written);
        }

        void Shutdown() {
            Flush();
            active = false;
            if (worker.joinable()) {
                published.store(Stop, std::memory_order_release);
                published.notify_one();
                worker.join();
                published.store(0);
                completed.store(0);
                written = 0;
            }
        }
        ~Recorder() { Shutdown(); }
    };
    Recorder recorder;
    unsigned nesting = 0;
}

void GxRecording::Begin() {
    if (++nesting == 1) recorder.active = enabled && s.ready && recorder.Start();
}
void GxRecording::Drain() { recorder.Flush(); }
void GxRecording::End() {
    if (nesting && --nesting == 0) {
        recorder.Flush();
        recorder.active = false;
    }
}

namespace gxvk::vk::pipelines
{
    bool Init()
    {
        if (s.ready) return true;
        const context::Handles* h = context::Get();
        if (!h || !h->dapi || !h->iapi)
        {
            Write(Warn, "vulkan: pipelines: Init() without a device; declining");
            return false;
        }
        s.device = h->device;
        s.dapi   = h->dapi;
        const loader::Device& d = *s.dapi;

        VkPhysicalDeviceProperties props = {};
        h->iapi->GetPhysicalDeviceProperties(h->physical, &props);
        s.anisoMax  = h->samplerAnisotropy ? props.limits.maxSamplerAnisotropy : 1.0f;
        s.regsAlign = props.limits.minUniformBufferOffsetAlignment ? static_cast<uint32_t>(props.limits.minUniformBufferOffsetAlignment) : 256u;
        s.wireframe = h->fillModeNonSolid;
        if (props.limits.maxUniformBufferRange < kSliceBytesMax)
        {
            Write(Error, "vulkan: pipelines: maxUniformBufferRange %u cannot hold a %u-byte slice; declining", props.limits.maxUniformBufferRange, kSliceBytesMax);
            return false;
        }

        s.entries = new (std::nothrow) Entry[kMaxPipelines];
        if (!s.entries)
        {
            Write(Error, "vulkan: pipelines: cannot allocate the pipeline table");
            return false;
        }

        if (!CreatePrograms() || !CreateRegsLayout() || !CreateDescriptorObjects())
        {
            Shutdown();
            return false;
        }

        // The set-1 sets, one per uniform chunk, for the session.
        VkDescriptorPoolSize size = {};
        size.type            = VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER_DYNAMIC;
        size.descriptorCount = frame::kFramesInFlight * kMaxRegsChunks;
        VkDescriptorPoolCreateInfo pool = {};
        pool.sType         = VK_STRUCTURE_TYPE_DESCRIPTOR_POOL_CREATE_INFO;
        pool.maxSets       = frame::kFramesInFlight * kMaxRegsChunks;
        pool.poolSizeCount = 1;
        pool.pPoolSizes    = &size;
        VkResult r = d.CreateDescriptorPool(s.device, &pool, nullptr, &s.regsPool);
        if (r != VK_SUCCESS)
        {
            s.regsPool = VK_NULL_HANDLE;
            Write(Error, "vulkan: pipelines: vkCreateDescriptorPool (set 1) failed: %s", ResultName(r));
            Shutdown();
            return false;
        }

        LoadWarmCache(props);

        if (!memory::CreateBuffer(kConstantBytes, VK_BUFFER_USAGE_VERTEX_BUFFER_BIT, memory::Where::Stream, s.constant) || !s.constant.block.mapped)
        {
            Write(Error, "vulkan: pipelines: no buffer for the constant stream");
            Shutdown();
            return false;
        }
        std::memset(s.constant.block.mapped, 0, kConstantBytes);
        std::memset(static_cast<uint8_t*>(s.constant.block.mapped) + kConstantColourOffset, 0xFF, 16);
        // Same four index bytes as CM2Shared::SetVertices for a one-bone
        // section, now fetched once per instance from an immutable stream.
        auto* rigid = static_cast<uint8_t*>(s.constant.block.mapped) + kRigidOffset;
        for (uint32_t i = 0; i < kRigidCapacity; ++i)
        {
            const uint32_t word = GxRigid::BoneWord(i);
            std::memcpy(rigid + 4 * i, &word, sizeof word);
        }
        memory::FlushHost(s.constant.block);

        s.ready = true;
        Write(Debug, "vulkan: pipelines: ready (%u own vertex and %u own fragment programs, %u-byte push constants, %u set-0 sets per frame, uniform slices of %u / %u bytes at alignment %u in %u KiB chunks)",
              kVertexPrograms - 1, kFragmentPrograms - 1, kPushBytes, kSetsPerSlot, kSliceBytesSmall, kSliceBytesLarge, s.regsAlign, kRegsChunkBytes / 1024);
        return true;
    }

    void FinishRigidJobs() { CollectRigid(true, 0); }

    void Shutdown()
    {
        recorder.Shutdown();
        FinishRigidJobs();
        if (!s.dapi || !s.device) return;
        const loader::Device& d = *s.dapi;
        if (s.ready) SaveWarmCache();
        DropPipelines();
        DestroySamplers();
        DestroyDescriptorObjects();
        if (s.regsPool != VK_NULL_HANDLE) d.DestroyDescriptorPool(s.device, s.regsPool, nullptr);
        DestroyLayouts();
        memory::DestroyBuffer(s.constant);
        if (s.cache != VK_NULL_HANDLE) d.DestroyPipelineCache(s.device, s.cache, nullptr);
        DestroyPrograms();
        delete[] s.entries;
        s = State();
    }

    void ForgetBound()
    {
        GxRecording::Drain();
        s.bound = Bound();
    }

    bool Record(VkCommandBuffer cmd, VkRenderPass pass, uint32_t passGeneration, uint64_t serial, uint32_t slot, const Draw& draw)
    {
        if (draw.depthWrite && (!draw.depthTest || draw.depthFunc == 2)) RigidDepth::Invalidate();
        if (!s.ready || !cmd || pass == VK_NULL_HANDLE)
        {
            ++s.stats.skipped;
            return false;
        }
        if (draw.rigidInstances > 1 && (!draw.indexed || draw.rigidInstances > kRigidCapacity ||
            draw.streamCount >= kMaxStreams || draw.vertex != VertexProgram::Translated ||
            !draw.vertexRecord || !(draw.vertexRecord->inputMask & (1u << manifest::kBlendIndices0)) ||
            !(draw.attribMask & (1u << 2)) || draw.attribs[2].format != VK_FORMAT_R8G8B8A8_USCALED ||
            draw.vertexRows < GxRigid::PaletteStart + 3 * draw.rigidInstances))
            return false;

        if (draw.streamCount == 0 || draw.streamCount > kMaxStreams || !(draw.attribMask & (1u << kAttribPosition)) || draw.count == 0)
        {
            ++s.stats.skipped;
            return false;
        }

        // A new render pass generation: the pipelines were built against a pass that no longer
        // exists. The frame made the device idle before it dropped that pass.
        if (passGeneration != s.passGen)
        {
            GxRecording::Drain();
            FinishRigidJobs();
            DropPipelines();
            s.passGen = passGeneration;
        }

        // PassesFor shares one canonical pass per colour format, including
        // offscreen targets. Do not learn or replay against the R32 shadow pass.
        if (!s.scenePass && (!frame::Target() || frame::Target()->format == VK_FORMAT_B8G8R8A8_UNORM)) {
            s.scenePass = pass;
            WarmPipelines(pass, passGeneration);
        }

        // The sampler-slot set: the pixel record's for a translated module, slots 0 and 1 for the
        // fixed-function stages, slot 0 alone otherwise.
        const bool translated = TranslatedFamily(draw.vertex) || TranslatedFamily(draw.fragment);
        const bool needsRegs = translated || draw.vertex == VertexProgram::FixedFunction || draw.fragment == FragmentProgram::FixedFunction;
        uint32_t samplerMask = 1u;
        uint32_t cubeMask    = 0;
        if (draw.fragment == FragmentProgram::Translated && draw.fragmentRecord)
        {
            samplerMask = draw.fragmentRecord->samplerMask;
            cubeMask    = draw.fragmentRecord->cubeMask;
        }
        else if (draw.fragment == FragmentProgram::FixedFunction || draw.fragment == FragmentProgram::FixedFunctionTranslated || draw.fragment == FragmentProgram::OutlineEdge)
            samplerMask = 3u;
        const auto* original = draw.allowRigidFallback && draw.rigidInstances > 1 ? &draw.attribs[2] : nullptr;
        const auto vs = draw.vertex == VertexProgram::Translated ? manifest::IndexOf(draw.vertexRecord) : manifest::kNoRecord;
        const auto ps = draw.fragment == FragmentProgram::Translated ? manifest::IndexOf(draw.fragmentRecord) : manifest::kNoRecord;
        // Direct map by shader pair, with exact verification on every hit.
        // Buffer handles, offsets, textures and constants are resolved live.
        const bool eligible = s.reuseKeys && draw.streamCount == 1 && vs != manifest::kNoRecord &&
                              ps != manifest::kNoRecord && draw.rigidInstances == 1;
        const unsigned bucket = (vs * 73u + ps * 17u + draw.blend * 31u + draw.cull +
                                 97u * unsigned(draw.depthWrite) + 53u * draw.attribMask) & 255u;
        const Entry* entry = eligible ? s.recent[bucket] : nullptr;
        if (entry) {
            const auto& k = entry->key;
            if (k.pass != pass || k.passGen != passGeneration || k.vertexRecord != vs ||
                k.fragmentRecord != ps || k.stride[0] != draw.streams[0].stride ||
                k.attribMask != draw.attribMask || k.topology != draw.topology || k.blend != draw.blend ||
                k.depthTest != uint32_t(draw.depthTest) || k.depthWrite != uint32_t(draw.depthWrite) ||
                k.depthFunc != draw.depthFunc || k.cull != draw.cull ||
                k.colourMask != (draw.colourMask & 15u) || k.wireframe != uint32_t(draw.wireframe && s.wireframe) ||
                s.layouts[k.layoutIndex].mask != samplerMask) entry = nullptr;
            else {
                for (uint32_t a : ActiveSlots{draw.attribMask & ((1u << kAttribCount)-1)})
                    if (std::memcmp(&k.attribs[a], &draw.attribs[a], sizeof(Attribute))) {
                        entry = nullptr;
                        break;
                    }
            }
        }
        if (entry) ++s.stats.recentHits;
        else {
            uint32_t layoutIndex = 0;
            if (!LayoutFor(samplerMask, layoutIndex))
            {
                ++s.stats.skipped;
                return false;
            }

            Key k;
            std::memset(&k, 0, sizeof k);
            k.pass        = pass;
            k.passGen     = passGeneration;
            k.streamCount = draw.streamCount;
            for (uint32_t i = 0; i < draw.streamCount; ++i) k.stride[i] = draw.streams[i].stride;
            k.attribMask = draw.attribMask;
            for (uint32_t a : ActiveSlots{draw.attribMask & ((1u << kAttribCount) - 1)})
                k.attribs[a] = draw.attribs[a];
            if (draw.rigidInstances > 1)
            {
                // GxVA_BlendIndices is attribute 2. Preserve the mesh stride and format.
                const uint32_t stream = k.streamCount++;
                k.instanceRateMask = 1u << stream;
                k.stride[stream] = 4;
                k.attribs[2].binding = stream;
                k.attribs[2].offset = 0;
            }
            k.topology       = draw.topology;
            k.blend          = draw.blend;
            k.depthTest      = draw.depthTest ? 1u : 0u;
            k.depthWrite     = draw.depthWrite ? 1u : 0u;
            k.depthFunc      = draw.depthFunc;
            k.cull           = draw.cull;
            k.colourMask     = draw.colourMask & 0xFu;
            k.wireframe      = (draw.wireframe && s.wireframe) ? 1u : 0u;
            k.vertex         = static_cast<uint32_t>(draw.vertex);
            k.fragment       = static_cast<uint32_t>(draw.fragment);
            k.vertexRecord   = vs;
            k.fragmentRecord = ps;
            k.layoutIndex    = layoutIndex;

            entry = Lookup(k, original, serial);
            if (eligible && entry && entry->pipeline) s.recent[bucket] = entry;
        }
        if (original && (!entry || !entry->pipeline)) return false;
        if (!entry || entry->pipeline == VK_NULL_HANDLE)
        {
            ++s.stats.skipped;
            return false;
        }
        const LayoutEntry& layout = s.layouts[entry->key.layoutIndex];

        // Set 0: the images of the mask's slots (the fragment programs sample what they declare
        // unconditionally, so every slot binds a valid image of its kind).
        Texture stages[kTextureStages];
        if (!StageImages(draw, layout, cubeMask, stages))
        {
            ++s.stats.cubeMismatch;
            ++s.stats.skipped;
            return false;
        }
        const VkDescriptorSet set0 = DescriptorFor(slot, serial, layout, stages);
        if (set0 == VK_NULL_HANDLE)
        {
            ++s.stats.skipped;
            return false;
        }

        // Set 1: the constant slice, for the translated family.
        VkDescriptorSet set1    = VK_NULL_HANDLE;
        uint32_t        offset1 = 0;
        if (needsRegs && !RegsSlice(slot, serial, draw, set1, offset1))
        {
            ++s.stats.skipped;
            return false;
        }

        if (draw.indexed && draw.indexBuffer == VK_NULL_HANDLE)
        {
            ++s.stats.skipped;
            return false;
        }
        // Keep pooled geometry bound. Residual bytes stay in the binding
        // offset, so the exact fetch address is unchanged even for suballocations.
        // The index buffer contains uint16_t indices. Leave full headroom.
        uint32_t base = 0;
        if (s.rebase && entry->canRebase && draw.indexed && draw.streamCount == 1 &&
            draw.streams[0].offset && draw.streams[0].stride && !(draw.streams[0].stride & 3u) &&
            draw.vertexOffset >= 0 && draw.vertexOffset <= INT32_MAX - 65535) {
            const auto shift = draw.streams[0].offset / draw.streams[0].stride;
            if (shift <= uint32_t(INT32_MAX - 65535 - draw.vertexOffset)) base = uint32_t(shift);
            s.stats.rebased += base != 0;
        }
        s.stats.noPushDraws += !entry->needsPush;
        if (nesting) ++GxRecording::submitted;
        if (recorder.active)
            recorder.Enqueue(cmd, serial, entry->pipeline, layout.layout, set0, set1, offset1, entry->needsPush, base, draw);
        else
            Emit(cmd, serial, entry->pipeline, layout.layout, set0, set1, offset1, entry->needsPush, base, draw);
        if (draw.rigidInstances > 1)
        {
            ++s.stats.rigidDraws;
            s.stats.rigidInstances += draw.rigidInstances;
        }
        ++s.stats.drawn;
        return true;
    }

    void GetStats(Stats& out) { out = s.stats; }
}
