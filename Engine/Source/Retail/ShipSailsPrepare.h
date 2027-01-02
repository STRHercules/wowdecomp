#pragma once

// Aetheria: gives each sail of a ship hull its own bone, so the client can roll it up to its yard (ShipSails.h in the client).
// The retail hulls are single rigid meshes with no furl animation. Only CascSource.cpp includes this.

#include <algorithm>
#include <cstdint>
#include <cstring>
#include <vector>

#include "WoW/Source/Object/ObjectClient/ShipSailMark.h"

namespace ShipSails {

struct VertexRange {
    uint16_t first, last;
};
struct Sail {
    const VertexRange* ranges;
    uint16_t count;
    float pivot[3]; // the middle of the sail's top edge
    bool lower;     // another sail hangs above it
};
struct ShipModel {
    uint32_t file;
    const Sail* sails;
    uint16_t count;
};

#include "ShipSailData.inc"

inline uint32_t Get32(const std::vector<uint8_t>& b, size_t at) { uint32_t v; std::memcpy(&v, b.data() + at, 4); return v; }
inline uint16_t Get16(const std::vector<uint8_t>& b, size_t at) { uint16_t v; std::memcpy(&v, b.data() + at, 2); return v; }
inline void Set32(std::vector<uint8_t>& b, size_t at, uint32_t v) { std::memcpy(b.data() + at, &v, 4); }
inline void Set16(std::vector<uint8_t>& b, size_t at, uint16_t v) { std::memcpy(b.data() + at, &v, 2); }

// The prepared model: adds one bone per sail, moves the sail's vertices onto it, and appends a bone palette of
// every bone (the last m_bones.count bone combos). Leaves anything unexpected untouched.
inline void PrepareModel(std::vector<uint8_t>& m, uint32_t file) {
    const ShipModel* ship = nullptr;
    for (const ShipModel& candidate : kShips)
        if (candidate.file == file) ship = &candidate;
    if (!ship || m.size() < 0x130) return;
    const uint32_t bones = Get32(m, 0x2c), boneAt = Get32(m, 0x30), vertices = Get32(m, 0x3c), vertexAt = Get32(m, 0x40);
    const uint32_t combos = Get32(m, 0x78), comboAt = Get32(m, 0x7c), total = bones + ship->count;
    if (!bones || total > 200 || size_t(boneAt) + size_t(bones) * 88 > m.size() ||
        size_t(vertexAt) + size_t(vertices) * 48 > m.size() || size_t(comboAt) + size_t(combos) * 2 > m.size())
        return;
    for (uint16_t s = 0; s < ship->count; ++s)
        for (uint16_t r = 0; r < ship->sails[s].count; ++r)
            if (ship->sails[s].ranges[r].last >= vertices) return; // not the model the table was made from
    std::vector<uint8_t> grown(m.begin() + boneAt, m.begin() + boneAt + size_t(bones) * 88);
    for (uint16_t s = 0; s < ship->count; ++s) {
        const Sail& sail = ship->sails[s];
        // The bone this sail already hangs on (bone 0 on a rigid hull); the new bone is posed from it.
        uint32_t base = m[vertexAt + size_t(sail.ranges[0].first) * 48 + 16];
        if (base >= bones) base = 0;
        std::vector<uint8_t> bone(88, 0);
        Set32(bone, 0, 0xffffffffu);            // no key bone
        Set16(bone, 8, uint16_t(base));         // untouched, it moves exactly as before
        Set16(bone, 10, BoneMark);
        Set32(bone, 12, (sail.lower ? 1u : 0u) | base << 8);
        for (size_t track : {size_t(16), size_t(36), size_t(56)}) Set16(bone, track + 2, 0xffff); // no global sequence
        std::memcpy(bone.data() + 76, sail.pivot, 12);
        grown.insert(grown.end(), bone.begin(), bone.end());
        for (uint16_t r = 0; r < sail.count; ++r)
            for (uint32_t v = sail.ranges[r].first; v <= sail.ranges[r].last; ++v) {
                const size_t at = vertexAt + size_t(v) * 48 + 12;
                const uint8_t rigid[8] = {255, 0, 0, 0, uint8_t(bones + s), 0, 0, 0};
                std::memcpy(m.data() + at, rigid, 8);
            }
    }
    std::vector<uint8_t> palette(m.begin() + comboAt, m.begin() + comboAt + size_t(combos) * 2);
    palette.resize(palette.size() + size_t(total) * 2, 0);
    for (uint32_t i = 0; i < total; ++i) Set16(palette, (size_t(combos) + i) * 2, uint16_t(i));
    while (m.size() % 16) m.push_back(0);
    Set32(m, 0x2c, total);
    Set32(m, 0x30, uint32_t(m.size()));
    m.insert(m.end(), grown.begin(), grown.end());
    Set32(m, 0x78, combos + total);
    Set32(m, 0x7c, uint32_t(m.size()));
    m.insert(m.end(), palette.begin(), palette.end());
}

// Each skin of such a model: sections that hold sail vertices switch to the all-bones palette.
inline void PrepareSkin(std::vector<uint8_t>& b, const std::vector<uint8_t>& m) {
    if (m.size() < 0x130 || b.size() < 48) return;
    const uint32_t bones = Get32(m, 0x2c), boneAt = Get32(m, 0x30), vertices = Get32(m, 0x3c), vertexAt = Get32(m, 0x40);
    if (!bones || bones > 200 || size_t(boneAt) + size_t(bones) * 88 > m.size()) return;
    uint32_t first = 0;
    while (first < bones && Get16(m, boneAt + size_t(first) * 88 + 10) != BoneMark) ++first;
    if (first == bones || Get16(m, boneAt + size_t(first) * 88 + 8) != Get32(m, boneAt + size_t(first) * 88 + 12) >> 8 || Get32(m, boneAt + size_t(first) * 88) != 0xffffffffu)
        return;
    const uint32_t combos = Get32(m, 0x78), comboAt = Get32(m, 0x7c), all = combos - bones;
    const uint32_t indices = Get32(b, 4), indexAt = Get32(b, 8), paletteAt = Get32(b, 24);
    const uint32_t sections = Get32(b, 28), sectionAt = Get32(b, 32);
    if (size_t(indexAt) + size_t(indices) * 2 > b.size() || size_t(paletteAt) + size_t(indices) * 4 > b.size() ||
        size_t(sectionAt) + size_t(sections) * 48 > b.size())
        return;
    auto vertexOf = [&](uint32_t skinVertex) -> size_t {
        const uint32_t v = Get16(b, indexAt + size_t(skinVertex) * 2);
        return vertexAt + size_t(v < vertices ? v : 0) * 48;
    };
    for (uint32_t i = 0; i < sections; ++i) {
        const size_t p = sectionAt + size_t(i) * 48;
        const uint32_t start = Get16(b, p + 4), end = start + Get16(b, p + 6), combo = Get16(b, p + 14);
        if (end > indices) continue;
        bool holdsSails = false;
        for (uint32_t v = start; v < end && !holdsSails; ++v) holdsSails = m[vertexOf(v) + 16] >= first;
        if (!holdsSails) continue;
        for (uint32_t v = start; v < end; ++v) {
            const size_t vertex = vertexOf(v);
            uint8_t* slot = b.data() + paletteAt + size_t(v) * 4;
            const bool sail = m[vertex + 16] >= first;
            for (uint32_t k = 0; k < 4; ++k) {
                const size_t entry = size_t(combo) + slot[k];
                const uint16_t global = entry < combos ? Get16(m, comboAt + entry * 2) : uint16_t(0);
                slot[k] = sail ? uint8_t(k ? 0 : m[vertex + 16]) : uint8_t(m[vertex + 12 + k] ? global : 0);
            }
        }
        Set16(b, p + 12, uint16_t(bones));
        Set16(b, p + 14, uint16_t(all));
        if (Get32(b, 44) && Get32(b, 44) < bones) Set32(b, 44, bones);
    }
}

} // namespace ShipSails
