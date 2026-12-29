#pragma once
#include <cstddef>
#include <cstdint>

struct ShipSurfaceData {
    const short (*faces)[9];
    size_t count;
    bool native;
};

inline ShipSurfaceData ShipSurface(uint32_t entry) {
    switch (entry) {
#include "ShipDecks.inl"
    default:
        return {};
    }
}

// The server's deck rule (mod-seamless-ocean OnDeck): over a deck face, from just under it to a jump above it.
inline bool OverDeck(uint32_t entry, float px, float py, float pz) {
    ShipSurfaceData mesh = ShipSurface(entry);
    float x = px * 100.0f, y = py * 100.0f;
    for (size_t i = 0; i < mesh.count; ++i) {
        const short* p = mesh.faces[i];
        float ax = float(p[3] - p[0]), ay = float(p[4] - p[1]), bx = float(p[6] - p[0]), by = float(p[7] - p[1]);
        float det = ax * by - ay * bx;
        float u = ((x - p[0]) * by - (y - p[1]) * bx) / det;
        float v = ((y - p[1]) * ax - (x - p[0]) * ay) / det;
        if (!(u >= -0.05f && v >= -0.05f && u + v <= 1.05f))
            continue;
        float height = (p[2] + u * (p[5] - p[2]) + v * (p[8] - p[2])) * 0.01f;
        if (pz >= height - 0.6f && pz <= height + 3.0f)
            return true;
    }
    return false;
}
