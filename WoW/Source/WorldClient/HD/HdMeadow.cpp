// Not in the original binary. See HdMeadow.h.
#include "WoW/Source/WorldClient/HD/HdMeadow.h"

#include <algorithm>
#include <cmath>
#include <cstring>

#include "WoW/Source/DB/DBClient/DBClient.h"
#include "WoW/Source/DB/Rec/GroundEffectDoodadRec.h"
#include "WoW/Source/DB/Rec/GroundEffectTextureRec.h"
#include "WoW/Source/DB/Rec/LiquidTypeRec.h"
#include "WoW/Source/WorldClient/Map.h"
#include "WoW/Source/WorldClient/MapChunk.h"
#include "WoW/Source/WorldClient/Types.h"
#include "WoW/Source/WorldClient/World.h"

namespace {
    using namespace HD::Meadow;

    constexpr int32_t kGrid = 64;                   // cells a side, a ring the camera moves through; wider than the reach
    static_assert(kGrid * kCell > 2.0f * (kReach + kCell));
    constexpr uint32_t kProbesPerFrame = 48;
    constexpr double kRecheckSeconds = 10.0;        // buildings stream in after the terrain
    constexpr float kRoofSearch = 40.0f;
    constexpr uint32_t kRoofFlags = 0x01000124;     // LivingWind's roof rays
    constexpr float kSteepest = 1.0f;
    constexpr float kDeepestWater = 1.5f;           // plants still show in the shallows, not in open water
    constexpr int32_t kSnowTerrain = 3;             // TerrainType.dbc
    constexpr int32_t kFreshWater = 0;              // LiquidType.dbc, its third field: 1 ocean, 2 magma, 3 slime

    Cell s_cells[kGrid * kGrid];
    int32_t s_map = -1;
    uint32_t s_probes = 0;

    // Whether plants grow on this square of the chunk (CMapChunk::CreateDetailDoodads' own tests).
    bool Overgrown(const CMapChunk* chunk, int32_t row, int32_t col) {
        if (!chunk->m_header || !chunk->m_header->m_nLayers || !chunk->m_layers || !chunk->m_predTexture || !chunk->m_lowQualityTexMap) return false;
        if (((chunk->m_predTexture[row] >> col) & 1) || chunk->m_header->HoleAt(row, col)) return false;
        const uint32_t layer = (reinterpret_cast<const uint16_t*>(chunk->m_lowQualityTexMap)[row] >> (2 * col)) & 3;
        if (layer >= chunk->m_header->m_nLayers) return false;
        const GroundEffectTextureRec* effect = g_groundEffectTextureDB.GetRecord(chunk->m_layers[layer].m_offectId);
        if (!effect || effect->m_sound == kSnowTerrain) return false;
        for (int32_t id : effect->m_doodadID) {
            const GroundEffectDoodadRec* doodad = id > 0 ? g_groundEffectDoodadDB.GetRecord(id) : nullptr;
            if (doodad && HD::Meadow::Plant(doodad->m_doodadpath)) return true;
        }
        return false;
    }

    // Looks at the ground of a cell: is it a home, and how does it lie. False when its terrain is not loaded.
    bool Probe(Cell& cell, double now) {
        const float x = (cell.i + 0.5f) * kCell, y = (cell.j + 0.5f) * kCell;
        C3Vector at(x, y, 0.0f);
        CMapChunk* chunk = nullptr;
        float z = 0.0f;
        const bool ground = CMap::LinkStaticEntityGetChunk(at, &z, &chunk);
        if (!chunk) return false;
        const int32_t col = static_cast<int32_t>(std::floor((17066.666f - y) * 0.24f)) & 7;
        const int32_t row = static_cast<int32_t>(std::floor((17066.666f - x) * 0.24f)) & 7;
        cell.ground = ground;
        cell.water = -1.0e6f;
        bool home = false, pond = false;
        if (ground) {
            CMapChunk* beside = nullptr;
            float zx = z, zy = z;
            C3Vector north(x + 1.0f, y, 0.0f), west(x, y + 1.0f, 0.0f);
            if (!CMap::LinkStaticEntityGetChunk(north, &zx, &beside)) zx = z;
            if (!CMap::LinkStaticEntityGetChunk(west, &zy, &beside)) zy = z;
            cell.z = z;
            cell.slopeX = zx - z;
            cell.slopeY = zy - z;
            home = Overgrown(chunk, row, col) && std::fabs(cell.slopeX) < kSteepest && std::fabs(cell.slopeY) < kSteepest;
            const C3Vector feet(x, y, z);
            int32_t type = 0;
            float level = 0.0f;
            if (CMap::QueryLiquidTerrain(&feet, &type, &level, 0)) {
                cell.water = level;
                home = home && level - z < kDeepestWater;
                const LiquidTypeRec* liquid = g_liquidTypeDB.GetRecord(type);
                pond = liquid && liquid->m_soundBank == kFreshWater && level > z;
            }
        }
        if (home || pond) {
            const float from = pond ? std::max(z, cell.water) : z;
            C3Vector hit;
            float fraction = 1.0f;
            if (World::Intersect(C3Vector(x, y, from + 0.5f), C3Vector(x, y, from + kRoofSearch), &hit, &fraction, kRoofFlags, nullptr)) home = pond = false;
        }
        cell.pond = pond;
        if (home && !(cell.known && cell.home)) cell.since = now;
        cell.home = home;
        cell.known = true;
        cell.checked = now;
        return true;
    }
}

void HD::Meadow::Begin() {
    s_probes = 0;
    if (s_map == s_mapId) return;
    s_map = s_mapId;
    for (Cell& cell : s_cells) cell = Cell();
}

const HD::Meadow::Cell* HD::Meadow::At(int32_t i, int32_t j, double now) {
    Cell& cell = s_cells[(i & (kGrid - 1)) * kGrid + (j & (kGrid - 1))];
    if (cell.i != i || cell.j != j) {
        cell = Cell();
        cell.i = i;
        cell.j = j;
    }
    if ((!cell.known || now - cell.checked > kRecheckSeconds) && s_probes < kProbesPerFrame) {
        ++s_probes;
        if (!Probe(cell, now)) cell.known = false;
    }
    return cell.known ? &cell : nullptr;
}

bool HD::Meadow::Plant(const char* model) {
    if (!model) return false;
    char name[64];
    size_t n = 0;
    for (; model[n] && n + 1 < sizeof name; ++n) name[n] = static_cast<char>(model[n] >= 'A' && model[n] <= 'Z' ? model[n] + 32 : model[n]);
    name[n] = 0;
    // Dun Morogh, Dragonblight, the Storm Peaks
    for (const char* cold : { "dun", "db", "stm" }) {
        if (!std::strncmp(name, cold, std::strlen(cold))) return false;
    }
    for (const char* plant : { "gra", "bus", "flo", "shrub", "clov", "mush" }) {
        if (std::strstr(name, plant)) return true;
    }
    return false;
}
