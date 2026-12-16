#pragma once

// Tile window including the two-chunk prefetch guard from PrepareAreaOfInterest.
// Outside the window, a tile may be replaced only by its own horizon mesh.
struct TerrainDetailWindow {
    int left = 0, top = 0, right = 63, bottom = 63;

    static constexpr TerrainDetailWindow Around(int x, int y, float detail) {
        const int r = 1 + static_cast<int>(detail * 1.25f * 0.03f);
        return {(((x-r) & ~1) - 2) >> 4, (((y-r) & ~1) - 2) >> 4,
                (((x+r) & ~1) + 3) >> 4, (((y+r) & ~1) + 3) >> 4};
    }

    // Only stage files near a boundary. Staged tiles are excluded from
    // UpdateArea until the original detail window includes them.
    constexpr bool Border(int x, int y, const TerrainDetailWindow& ahead) const {
        return UseHorizon(x, y, true) && !ahead.UseHorizon(x, y, true);
    }

    constexpr bool UseHorizon(int x, int y, bool covered) const {
        return covered && (x < left || x > right || y < top || y > bottom);
    }
};

inline TerrainDetailWindow g_terrainDetailWindow;
inline TerrainDetailWindow g_terrainAheadWindow;
inline bool g_previousWorldRestored = false;
inline unsigned g_tilePrefetches = 0;
inline double g_tilePrefetchMs = 0;
inline unsigned g_horizonOnlyTiles = 0;
