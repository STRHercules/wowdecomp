#pragma once
#include <algorithm>
#include <cstdint>
#include <cmath>
#include <vector>

namespace Liquid {
// Sort compact snapshots. A qsort on CInstance* supplies pointer slots,
// not instances. Never read instance fields from the array storage.
struct DrawOrder {
    struct Key {
        uintptr_t material, settings, factory;
        float height;
        uint32_t index;
        bool operator==(const Key& rhs) const {
            return material == rhs.material && settings == rhs.settings &&
                   factory == rhs.factory && height == rhs.height && index == rhs.index;
        }
    };
    std::vector<Key> keys, sorted;
    bool transparent = false;

    template<class Instance>
    bool Sort(Instance** draws, uint32_t count, bool alpha) {
        if (count < 2) return false;
        bool same = alpha == transparent && keys.size() == count;
        keys.resize(count);
        for (uint32_t i = 0; i < count; ++i) {
            const auto& item = *draws[i];
            const float z = item.m_transform.d3;
            Key k{reinterpret_cast<uintptr_t>(item.m_material),
                  reinterpret_cast<uintptr_t>(item.m_settings),
                  reinterpret_cast<uintptr_t>(item.m_geomFactory),
                  std::isnan(z) ? 0.f : z, i};
            if (!(keys[i] == k)) {
                same = false;
                keys[i] = k;
            }
        }
        if (!same) {
            transparent = alpha;
            sorted = keys;
            std::sort(sorted.begin(), sorted.end(), [alpha](const Key& a, const Key& b) {
                if (a.material != b.material) return a.material < b.material;
                if (a.settings != b.settings) return a.settings < b.settings;
                if (a.factory != b.factory) return a.factory < b.factory;
                if (a.height != b.height) return alpha ? a.height > b.height : a.height < b.height;
                return a.index < b.index;
            });
        }
        return same;
    }
};
}
