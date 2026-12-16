#pragma once
#include <cstdint>

namespace GxTerrainBudget {
    inline uint64_t discreteHeapBytes = 0;
    // Preserve the normal turn reserve. A block contains two terrain cells.
    constexpr unsigned ExtraCells(bool vulkan, float farClip, uint64_t heap) {
        return vulkan && farClip >= 3500.f && heap >= (12ull << 30) ? 8192u : 0u;
    }
}
