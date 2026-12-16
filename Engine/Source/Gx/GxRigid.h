#pragma once

#include <cstdint>

class CGxBatch;

// The M2 palette starts at c31 and uses three rows per placement. Keep within
// the original 256-register file and the four packed unsigned-byte indices.
namespace GxRigid {
    inline bool enabled = false; // M2RigidInstancing, changed on the main thread
    // The rigid path consumes the same sorted lists as legacy batching. Request
    // them without changing the user's M2BatchDoodads preference.
    constexpr bool WantsGroups(bool legacy, bool rigid, bool vulkan) {
        return legacy || (rigid && vulkan);
    }

    // M2 uploads view-space lights in slot order, with no per-placement
    // origin. A group can share that upload only for identical live slots.
    template<class Lighting>
    bool SameLights(const Lighting& a, const Lighting& b) {
        if (a.m_lightCount != b.m_lightCount || a.m_lightCount > 4) return false;
        for (unsigned i = 0; i < a.m_lightCount; ++i)
            if (!a.m_lights[i] || a.m_lights[i] != b.m_lights[i]) return false;
        return true;
    }

    struct Coverage {
        uint64_t litCandidates = 0, litGrouped = 0, litGroups = 0;
        uint64_t opaque = 0, compatible = 0, grouped = 0, eligible = 0, fallback = 0;
        uint64_t nativeCandidates = 0, modelFlag = 0, batchFlag = 0, rigidSection = 0, localLights = 0;
    };
    inline Coverage coverage; // render thread, consumed at the end of the Vulkan perf window

    constexpr uint32_t Capacity = 64;
    constexpr uint32_t PaletteStart = 31;
    static_assert(PaletteStart + Capacity * 3 <= 256);

    constexpr uint32_t BoneWord(uint32_t instance) {
        return instance * 0x01010101u;
    }

    // Returns false without submitting the batch when the active shader cannot
    // consume a per-instance blend index. The caller retries with packed geometry.
    bool TryDraw(CGxBatch& batch, uint32_t instances);
}
