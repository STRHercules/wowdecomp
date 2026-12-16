#pragma once
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <vector>
#include "WoW/Source/WorldClient/GroundVisibility.h"

namespace RigidDepth {
struct Box {
    float lo[3]{}, hi[3]{};
    bool checked = false, valid = false, zeroIndices = false;
    template<class Skin, class Data, class Section>
    void Measure(Skin& skin, Data& data, const Section& section, uint32_t start) {
        checked = true;
        valid = false;
        const uint32_t first = section.m_vertexStart, end = first + section.m_vertexCount;
        if (!section.m_indexCount || start > skin.m_indices.m_count ||
            section.m_indexCount > skin.m_indices.m_count - start || end > skin.m_vertices.m_count) return;
        for (uint32_t i = 0; i < section.m_indexCount; ++i) {
            const uint32_t j = skin.m_indices[start+i];
            if (j < first || j >= end || skin.m_vertices[j] >= data.m_vertices.m_count) return;
            const auto& p = data.m_vertices[skin.m_vertices[j]].m_position;
            float xyz[] = {p.x,p.y,p.z};
            for (unsigned k=0; k<3; ++k) {
                if (!(std::abs(xyz[k]) < 65536.f)) return;
                if (!i || xyz[k] < lo[k]) lo[k] = xyz[k];
                if (!i || xyz[k] > hi[k]) hi[k] = xyz[k];
            }
        }
        valid = true;
    }

    // Interval transform of the indexed box by the actual c31+ palette rows.
    // Expand for floating point error and retain a cube enclosing all axes.
    GroundDepth::Sphere Transform(const float* rows) const {
        float mid[3], radius = 0;
        for (unsigned k=0; k<3; ++k, rows+=4) {
            float a = rows[3], b = a, magnitude = std::abs(a);
            for (unsigned j=0; j<3; ++j) {
                float x = rows[j]*lo[j], y = rows[j]*hi[j];
                if (!(std::abs(x) < 1.e6f && std::abs(y) < 1.e6f)) return {};
                a += std::min(x,y);
                b += std::max(x,y);
                magnitude += std::max(std::abs(x),std::abs(y));
            }
            if (!(magnitude < 1.e6f)) return {};
            mid[k] = (a+b)*.5f;
            radius = std::max(radius,(b-a)*.5f + magnitude*.000004f + .01f);
        }
        return {mid[0],mid[1],mid[2],radius};
    }
};

inline const Box* current = nullptr;
inline bool intact = false, gathering = false, ready = false;
inline uint64_t layer = 0, submitted = 0;
inline unsigned savedInLayer = 0;
inline unsigned tested = 0, matched = 0, removed = 0, skipped = 0, captures = 0;
inline std::vector<GroundDepth::Sphere> objects;
inline std::vector<float> bits;
inline GroundDepth::View view{};
inline size_t cursor = 0;
inline void Invalidate() { intact = gathering = ready = false; }
inline void Start(bool restore) {
    Invalidate();
    if (!restore) ++layer;
    cursor = 0;
}
inline bool Active() { return intact && (gathering || ready); }

inline bool Reject(const GroundDepth::Sphere& box) {
    if (gathering) {
        if (objects.size() < GroundDepth::SceneBounds::maxCount) objects.push_back(box);
        return false;
    }
    const size_t i = cursor++;
    ++tested;
    if (!ready || submitted != layer || i >= objects.size() || !(box.radius > 0) ||
        std::memcmp(&objects[i], &box, sizeof box)) return false;
    ++matched;
    return GroundDepth::SceneBounds::Hidden(bits.data(),i);
}

// Keep surviving placements in order. One survivor uses ordinary vertex
// blend indices (all zero for eligible sections) and the first palette row.
inline uint32_t Filter(const Box& box, const float* regs, uint32_t count, float* output, uint32_t rows) {
    uint32_t kept = 0;
    for (uint32_t i=0; i<count; ++i) {
        const float* bone = regs+31*4+i*12;
        if (Reject(box.Transform(bone))) {
            if (kept == i) std::memcpy(output,regs,rows*4*sizeof(float));
            continue;
        }
        if (kept != i) std::memcpy(output+31*4+kept*12,bone,12*sizeof(float));
        ++kept;
    }
    return kept;
}
}
