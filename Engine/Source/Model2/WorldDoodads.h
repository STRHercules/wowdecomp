#pragma once

#include <algorithm>
#include <cstdint>
#include <vector>

// Only the current world's placement list may opt into native grouping.
// Keep model layouts unchanged. No pointer survives the world animation pass.
namespace WorldDoodads {
    inline unsigned overlaps = 0, audits = 0, errors = 0;
    inline bool disableOverlap = false;
    inline bool OverlapSort(unsigned groups, unsigned first, unsigned second) {
        return !disableOverlap && groups >= 256 && (first >= 512 || second >= 512);
    }
    inline std::vector<uintptr_t> placements;

    inline void Add(const void* model) {
        placements.push_back(reinterpret_cast<uintptr_t>(model));
    }

    inline void Prepare() {
        std::sort(placements.begin(), placements.end());
    }

    inline bool Contains(const void* model) {
        return std::binary_search(placements.begin(), placements.end(), reinterpret_cast<uintptr_t>(model));
    }

    // After 64 entries, grow by half rather than copying the entire
    // model draw list for each eight new elements. Reserve takes an increment.
    inline uint32_t DrawListIncrement(uint32_t count) {
        return count < 64 ? 0 : count / 2;
    }

    inline size_t TableSize(size_t count) {
        size_t size = 512;
        while (size / 2 < count) size *= 2;
        return size;
    }
}
