#pragma once

// Keep these in sync with mod-seamless-ocean/tools/make_ocean_maps.py.
// Columns increase east, rows south. The overlaps in the WDLs belong to
// exactly one sea, even where four maps meet or a coordinate wraps.
namespace OceanAtlas {
    struct Frame {
        int map, parent, col, row;
        const char* name;
    };

    constexpr Frame frames[] = {
        {1461,   0, 107,   0, "SeamlessWestSea"},
        {1462,   1,   0,   0, "SeamlessEastSea"},
        {1463, 571,  31, -36, "SeamlessNorthSea"},
        {1464,  -1,   0, -36, "SeamlessNorthWestSea"},
        {1465,  -1, 107, -36, "SeamlessNorthEastSea"},
        {1466,  -1,  62,   0, "SeamlessCentralSea"},
        {1467,  -1,  92, -36, "SeamlessDragonSea"},
        {1468,  -1,  40,  62, "SeamlessSouthSea"},
        {1470,  -1, 102,  62, "SeamlessSouthEastSea"},
        {1471,  -1, 155,  62, "SeamlessSouthWestSea"},
    };
    constexpr int width = 168, height = 151;
    constexpr int Wrap(int value, int span) {
        const int r = value % span;
        return r < 0 ? r + span : r;
    }

    constexpr int Owner(int col, int row) {
        col = Wrap(col - 2, width) + 2;
        row = Wrap(row + 35, height) - 35;
        if (row >= 63) return col >= 41 && col <= 102 ? 1468 : col >= 103 && col <= 155 ? 1470 : 1471;
        if (col >= 33 && col <= 92 && row < 4) return 1463;
        if (row <= 0) return col <= 32 ? 1464 : col <= 138 ? 1467 : 1465;
        return col <= 62 ? 1462 : col <= 108 ? 1466 : 1461;
    }

    constexpr const Frame* Find(int map) {
        for (const auto& f : frames)
            if (map == f.map || (map >= 0 && map == f.parent)) return &f;
        return nullptr;
    }
}
