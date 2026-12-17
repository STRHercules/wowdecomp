#pragma once
#include <cstdint>

class CMapAreaLow;
namespace TerrainHorizon {
    // Walk outward from the eye in square rings, restarting after a complete
    // sweep. Keep only coordinates between frames: streaming may free a tile.
    struct Sweep {
        int x = 0, y = 0, dx = 1, dy = 0;
        // Start at the first cell after completing square ring r. One
        // whole cell of slack covers fractional eye position and rounding.
        void StartOutside(float reach) {
            if (x || y || reach < 100.f || reach > 2400.f) return;
            const int r = int(reach / 48.f) - 1; // 48 > sqrt(2) * 100/3
            x = r + 1;
            y = -r;
            dx = 0;
            dy = 1;
        }
        void Advance(int radius) {
            if (x == radius && y == -radius) { *this = {}; return; }
            x += dx;
            y += dy;
            if (x == y || (x < 0 && x == -y) || (x > 0 && x == 1 - y)) {
                int t = dx;
                dx = -dy;
                dy = t;
            }
        }
    };

    inline unsigned warmed = 0, cold = 0, blends = 0;
    inline unsigned distantVisits = 0, distantLoops = 0, reserveStops = 0;
    inline unsigned distantWarm = 0, distantCold = 0, fallbackCold = 0;
    // This query never initiates a load. An untried horizon texture is
    // allowed to use the normal horizon warmup budget before speculation.
    bool MissingSurface(unsigned x, unsigned y);
    inline bool NeedsFullDetail(bool exists, bool tried, bool textured, bool covered) {
        return !exists || !covered || (tried && !textured);
    }
    inline bool warming = false;
    inline double warmMs = 0;
    inline bool useDetailRadius = true;
    inline uint64_t replaced = 0, streamed = 0;
    bool TextureReady(const CMapAreaLow& area);
    void BlendOcean();
    const int16_t* CoastHeights(int col, int row);
    void WarmHorizon(int cx, int cy);

    // Point-to-square distance. Keep any chunk intersecting the detail disk.
    inline bool Outside(float dx, float dy, float radius) {
        constexpr float half = 16.666667f;
        float x = dx < -half ? -dx - half : dx > half ? dx - half : 0.f;
        float y = dy < -half ? -dy - half : dy > half ? dy - half : 0.f;
        return x*x + y*y > radius*radius;
    }

    inline bool Covered(unsigned x, unsigned y, const uint16_t* holes) {
        return !holes || !(holes[y & 15] & (1u << (x & 15)));
    }
    // A render batch can span two chunks. Dropping only one would leave a gap.
    template<class Chunk, class Predicate>
    inline bool CanReplace(float radius, Chunk* first, Chunk* second, Predicate covered) {
        return radius > 0.f && first && covered(*first) && (!second || covered(*second));
    }

    inline bool enabled = true;
    inline uint64_t textured = 0, drawn = 0;

    // Row-major WDL corner lattice, then half-cell centers.
    inline float UV(int coordinate, bool center) {
        return (coordinate + (center ? 0.5f : 0.f)) / 16.f;
    }

    // WDL stores 17x17 corners followed by 16x16 cell centers. Shared
    // edges use only their own height so adjacent tiles agree.
    inline int Shade(const int16_t* heights, int i) {
        int slope = 0;
        if (i >= 289) {
            const int cell = i - 289;
            const int p = cell + cell / 16;
            slope = heights[p] - heights[p + 18];
        } else if (i > 16 && i < 272 && i % 17 && i % 17 != 16) {
            slope = (heights[i - 18] - heights[i + 18]) / 2;
        }
        const int relief = slope < -48 ? -48 : slope > 48 ? 48 : slope;
        const int elevation = heights[i] / 16;
        return 91 + relief + (elevation < -16 ? -16 : elevation > 50 ? 50 : elevation);
    }

    inline float FogEnd(float farClip, bool vulkan, unsigned tiles) {
        return enabled && vulkan && tiles && farClip > 1.f ? farClip * 1.45f : 1.f;
    }
}
