#pragma once

#include <array>
#include <cstdint>
#include <string>
#include <vector>

namespace Retail {

// Retail (Legion and later) terrain rewritten in memory into the 3.3.5 layout CMap::LoadWdt and
// CMapArea::ProcessIffChunks read (WoW/Source/WorldClient/Map.cpp, MapArea.cpp). Port of wotlkconv's adt/convert.py
// and adt/wdt.py (liquid from adt/mh2o.py), without MCSE sound emitters. Chunks past 3.3.5's four texture layers keep the
// four that show most, and textures fade out toward chunks without them (not wotlkconv's limit_layers).

struct WdtTile {
    uint32_t x = 0, y = 0;      // tile column and row, as in <map>_<x>_<y>.adt
    uint32_t root = 0, obj0 = 0, tex0 = 0;
    uint32_t mapTexture = 0;    // baked terrain diffuse, MAID +20
    uint32_t minimap = 0;       // the tile's minimap texture (MAID), 0 for none
};

// What each of a tile's 256 chunks keeps after that cut, so the tile beside it can fade to match. An id is 0 or stands for
// one texture in any tile.
using KeptTextures = std::array<uint32_t, 4>;
struct TileTextures { std::vector<KeptTextures> chunks; };
bool ReadTileTextures(const std::vector<uint8_t>& tex0, TileTextures& out);

// Whether the client's AreaTable has an area. A converted terrain chunk keeps its retail area ID when it does (Blizzard
// never reuses one, so it names the same place), and 0 otherwise. Without a filter every chunk gets 0.
using AreaKnown = bool (*)(uint32_t area);
void SetAreaFilter(AreaKnown known);

// A terrain WDT (MPHD flag 0x200, MAID): keeps MVER/MPHD/MAIN with the flags 3.3.5 understands and lists the tiles.
bool PrepareWdt(const std::vector<uint8_t>& in, std::vector<uint8_t>& out, std::vector<WdtTile>& tiles, std::string& error);

// Merges a split tile (root, _obj0, _tex0) into one ADT with MHDR offsets, MCIN, name tables and MCRF.
// Textures, models and WMOs become retail\<fdid>.blp|.m2|.wmo names. adjoining: the tiles to the left, right, above and
// below (x-1, x+1, y-1, y+1), null entries where there is none; null keeps a seam on every tile edge.
// areaBase is added to every chunk's area ID before the AreaTable check (kPlaceAreaBase for a place).
bool PrepareAdt(const std::vector<uint8_t>& root, const std::vector<uint8_t>& obj0, const std::vector<uint8_t>& tex0,
    std::vector<uint8_t>& out, std::string& error, const TileTextures* const* adjoining = nullptr, uint32_t areaBase = 0);

// Not in the original: a place's Retail area IDs are moved into their own range, since many Retail IDs are our own IDs
// for other areas (Pandaria's 6001-6039 are Elwynn and Dun Morogh areas here). The places' AreaTable rows use these.
constexpr uint32_t kPlaceAreaBase = 100000;

// Moves a PrepareAdt result by whole tiles (columns dx, rows dy), as when a Retail map is placed inside another map
// (the seamless seas' places): MCNK positions, doodad and WMO positions and WMO bounds. Unique IDs get `place` in their
// top five bits, so objects of different places never share one; a retail ID past 27 bits fails.
bool ShiftAdt(std::vector<uint8_t>& adt, int dx, int dy, uint32_t place, std::string& error);

// Makes a prepared place tile float over the sea (the seamless seas' floating places, e.g. Zephras Isle): `cut` holds
// 8 bytes per MCNK (2048 in all), one byte per row of the chunk's 8x8 fine holes, bit x = column x (header 0x78's
// layout); they are ORed into the holes. Every chunk that has no ocean layer gets one at height `sea`, so ships sail
// under the land. Liquids already there come first (3.3.5 servers read only a chunk's first layer).
bool FloatAdt(std::vector<uint8_t>& adt, const std::vector<uint8_t>& cut, float sea, std::string& error);

// Lowers a prepared place tile's outer ground into the sea instead of cutting it (Zephras Isle at sea level): `sink`
// holds 19 bytes per MCNK, one bit per MCVT vertex in file order (145 of 152 bits), 1 = that vertex goes down to world
// height `floor` if it is above it. The bits come per vertex, not per hole, so a vertex shared by two tiles or chunks
// gets the same answer in both (the mask tool decides it over the whole place). MFBO's lowest plane (servers kill
// below it) goes 100 yd under the floor.
bool SinkAdt(std::vector<uint8_t>& adt, const std::vector<uint8_t>& sink, float floor, std::string& error);

// Moves a prepared place tile up or down by `dz` yards (Zephras Isle, lowered into the sea): every chunk's base height,
// doodad and WMO heights (and WMO bounds), its liquids' heights and the flight bounds (MFBO). Run before SinkAdt and
// FloatAdt, whose floor and sea are world heights.
bool LiftAdt(std::vector<uint8_t>& adt, float dz, std::string& error);

// A stock 3.3.5 model placed under a floating place (its underside rocks), in the place's own placement space.
struct ExtraDoodad {
    std::string model;            // MPQ path, e.g. world\expansion01\doodads\nagrand\rocks\nagrand_rockfloating_huge01.m2
    uint32_t uid = 0;             // below 2^27, the same in every tile that lists it
    float position[3] = {}, rotation[3] = {}, scale = 1, radius = 0; // radius: horizontal reach, for the chunk refs
};
// Adds `extra` to a Retail split tile's _obj0 (tile tx, ty) before PrepareAdt: names, placements and every chunk of the
// tile the model's radius reaches (PrepareAdt's own cover only reaches 12 yards times the scale).
bool AddDoodads(std::vector<uint8_t>& obj0, const std::vector<ExtraDoodad>& extra, uint32_t tx, uint32_t ty, std::string& error);

}
