#include "MapLowDetail.h"
#include "OceanAtlas.h"
#include "OceanFloor.h"
#include "WoW/Source/WorldClient/TerrainHorizon.h"
#include "WoW/Source/WorldClient/TerrainStreamRadius.h"
#include <cmath>
#include <deque>
#include <cstring>
#include "Engine/Source/BlizzardCore/SFile2-Core.h"
#include "Engine/Source/Storm/H/storm.h"
#include "Engine/Source/Tempest/CMath.h"
#include "WoW/Source/WorldClient/CWorldOcclusion.h"
#include "WoW/Source/WorldClient/FVBBList.h"
#include "WoW/Source/WorldClient/Map.h"
#include "WoW/Source/WorldClient/MapArea.h"
#include "WoW/Source/WorldClient/MapObj.h"
#include "WoW/Source/WorldClient/MapObjDef.h"
#include "WoW/Source/WorldClient/World.h"
#include "Engine/Source/Gx/CGxDevice/CGxDevice.h"
#include "Engine/Source/Gx/Gx.h"
#include "WoW/Source/WorldClient/DayNight__DNInfo.h"
#include "Engine/Source/Gx/CGxVertexPCT.h"
#include "Engine/Source/Gx/CGxTex.h"
#include "Engine/Source/Base/Handle.h"
#include "Engine/Source/Base/Status.h"
#include "Engine/Source/Services/Texture.h"
#include "Engine/Source/ShaderEffect/Types.h"
#if defined(WOWDECOMP_RETAIL_ASSETS)
#include "Engine/Source/Retail/CascSource.h"
#endif

namespace {
    constexpr uint32_t skylineFlag = 0x2;
    constexpr float tileSize = 1600.f / 3.f;
    // Store only above-water samples, once per client session. A deque keeps
    // the addresses stable for the intrusive render queue and vertex cache.
    struct CoastTile {
        CMapAreaLow area;
        int16_t heights[545];
    };
    std::deque<CoastTile> land;
    CMapAreaLow* coast[OceanAtlas::height][OceanAtlas::width];
    const OceanAtlas::Frame* activeFrame = nullptr;
    CMapLowDetail skylineSource;

    void ReleaseCoastBlocks() {
        for (auto& tile : land) {
            auto& area = tile.area;
            area.m_horizonLink.Unlink();
            if (area.m_block) {
                CMap::s_vbbList.Release(area.m_block);
                area.m_block = nullptr;
            }
        }
    }

    void LoadSkylines() {
        activeFrame = OceanAtlas::Find(s_mapId);
        if (!activeFrame || !land.empty()) return;

        for (const auto& f : OceanAtlas::frames) {
            char path[128];
            SStrPrintf(path, sizeof(path), "World\\Maps\\%s", f.name);
            skylineSource.Load(path, f.name);
            for (int n = 0; n < 4096; ++n) {
                const auto* source = skylineSource.m_areas[n];
                if (!source || !source->m_indexCount || source->m_bbox.t.z <= 0.f) continue;
                const int x = f.col + n % 64, y = f.row + n / 64;
                if (OceanAtlas::Owner(x, y) != f.map) continue;
                land.emplace_back();
                auto& tile = land.back();
                auto& area = tile.area;
                // The separate horizon ocean covers the submerged portion.
                // Detached tiles have no object heap handle. Keep m_index
                // reserved for the native 64 x 64 grid.
                area.m_objectIndex = OceanAtlas::Wrap(y, OceanAtlas::height) * OceanAtlas::width +
                    OceanAtlas::Wrap(x, OceanAtlas::width);
                for (int i = 0; i < 545; ++i)
                    tile.heights[i] = source->m_heights[i] > -12 ? source->m_heights[i] : -12;
                area.m_heights = tile.heights;
                area.m_flags = skylineFlag;
                area.m_indexCount = 3072;
                area.m_bbox.t.z = source->m_bbox.t.z;
                area.m_bbox.b.z = -12.f;
                area.m_sphere.c.z = (area.m_bbox.t.z - 12.f) * .5f;
                area.m_sphere.r = sqrtf(tileSize * tileSize * .5f + (area.m_sphere.c.z + 12.f) * (area.m_sphere.c.z + 12.f));
                area.m_topLeft.x = area.m_topLeft.y = -1.f;
                coast[OceanAtlas::Wrap(y, OceanAtlas::height)][OceanAtlas::Wrap(x, OceanAtlas::width)] = &area;
            }
            skylineSource.Unload();
        }
    }

    // Project only the camera's neighbourhood. One image per atlas cell,
    // including diagonal crossings at the two wrap seams. Foreign tiles
    // never enter the active ADT, collision or terrain replacement tables.
    void CullSkylines(int col, int row, int radius) {
        if (!activeFrame || !TerrainHorizon::enabled) return;
        const int cx = col >> 4, cy = row >> 4;
        const int reach = (radius >> 4) + 3;
        const int rx = reach < OceanAtlas::width / 2 ? reach : OceanAtlas::width / 2;
        const int ry = reach < OceanAtlas::height / 2 ? reach : OceanAtlas::height / 2;
        const int last = cx + rx - (2 * rx == OceanAtlas::width ? 1 : 0);
        for (int y = cy - ry; y <= cy + ry; ++y) {
            auto* strip = coast[OceanAtlas::Wrap(activeFrame->row + y, OceanAtlas::height)];
            for (int x = cx - rx; x <= last; ++x) {
                auto* area = strip[OceanAtlas::Wrap(activeFrame->col + x, OceanAtlas::width)];
                if (!area) continue;
                if (unsigned(x) < 64 && unsigned(y) < 64) {
                    auto* native = CMap::s_lowDetail.m_areas[64 * y + x];
                    if (native && native->m_bbox.t.z > 0.f) continue;
                }

                const float top = 17066.666f - y * tileSize;
                const float left = 17066.666f - x * tileSize;
                if (area->m_topLeft.x != top || area->m_topLeft.y != left) {
                    // Cached vertex positions are in the old coordinate frame.
                    if (area->m_block) {
                        CMap::s_vbbList.Release(area->m_block);
                        area->m_block = nullptr;
                    }
                    area->m_topLeft.x = area->m_bbox.t.x = top;
                    area->m_topLeft.y = area->m_bbox.t.y = left;
                    area->m_bbox.b.x = top - tileSize;
                    area->m_bbox.b.y = left - tileSize;
                    area->m_sphere.c.x = top - tileSize * .5f;
                    area->m_sphere.c.y = left - tileSize * .5f;
                }
                if (CWorldScene::FrustumCull(&area->m_bbox) || CWorldOcclusion::QueryVolumes(&area->m_sphere)) continue;
                if (World::s_farClip > 300.f && CWorldOcclusion::QueryBuffer(&area->m_bbox, 40)) continue;
                CWorldScene::AddHorizonChunk(area);
            }
        }
    }

    struct HorizonTile {
        CTexture* texture = nullptr;
        bool tried = false;
        uint32_t lastSeen = 0;
    };
    HorizonTile horizonTiles[4096];
    HorizonTile coastTextures[OceanAtlas::height][OceanAtlas::width];

    // The small local BLPs come from the owning map's minimap art. Index by
    // atlas position, never by the destination map's overlapping ADT number.
    CGxTex* CoastTexture(const CMapAreaLow& area) {
        if (!activeFrame || !TerrainHorizon::enabled || area.m_bbox.t.z <= 0.f) return nullptr;
        const bool foreign = (area.m_flags & skylineFlag) != 0;
        const int x = foreign ? int(area.m_objectIndex % OceanAtlas::width) :
            OceanAtlas::Wrap(area.m_index.x + activeFrame->col, OceanAtlas::width);
        const int y = foreign ? int(area.m_objectIndex / OceanAtlas::width) :
            OceanAtlas::Wrap(area.m_index.y + activeFrame->row, OceanAtlas::height);
        if (!coast[y][x]) return nullptr;
        auto& tile = coastTextures[y][x];
        if (!tile.tried) {
            static uint32_t frame = 0, requests = 0;
            if (frame != CWorld::frameCnt) {
                frame = CWorld::frameCnt;
                requests = 0;
            }
            if (requests >= 10) return nullptr;
            ++requests;
            tile.tried = true;
            char name[100];
            SStrPrintf(name, sizeof(name), "Textures\\OceanHorizon\\%d_%d.blp", x, y);
            CStatus status;
            tile.texture = TextureCreate(name, CGxTexFlags(GxTex_LinearMipLinear, 0, 0, 0, 0, 0, 1), &status, 1);
        }
        auto* tex = tile.texture ? TextureGetGxTex(tile.texture, 0, nullptr) : nullptr;
        return tex && tex->m_width > 1 && tex->m_height > 1 ? tex : nullptr;
    }

    void ReleaseHorizonTiles() {
        for (auto& row : coastTextures) {
            for (auto& tile : row) {
                if (tile.texture) HandleClose(reinterpret_cast<HOBJECT>(tile.texture));
                tile = {};
            }
        }
        for (auto& tile : horizonTiles) {
            if (tile.texture) HandleClose(reinterpret_cast<HOBJECT>(tile.texture));
            tile = {};
        }
    }

    CGxTex* HorizonTexture(const CMapAreaLow& area) {
#if defined(WOWDECOMP_RETAIL_ASSETS)
        // Retire cold tiles gradually while travelling across a seamless map.
        static uint32_t sweepFrame = 0;
        const uint32_t now = CWorld::frameCnt;
        if (sweepFrame != now) {
            sweepFrame = now;
            for (unsigned i = 0; i < 32; ++i) {
                auto& old = horizonTiles[(now % 128) * 32 + i];
                if (old.texture && now - old.lastSeen > 300) {
                    HandleClose(reinterpret_cast<HOBJECT>(old.texture));
                    old = {};
                }
            }
        }
        const unsigned index = 64 * area.m_index.y + area.m_index.x;
        auto& tile = horizonTiles[index];
        tile.lastSeen = now;
        if (!tile.tried) {
            // Limit cold lookups and never request a CDN download during rendering.
            static uint32_t frame = 0, requests = 0;
            if (frame != CWorld::frameCnt) {
                frame = CWorld::frameCnt;
                requests = 0;
            }
            if (requests >= 4) return nullptr;
            ++requests;
            tile.tried = true;
            char path[260];
            // Match the tile owner used by CMap::LoadArea across seamless retargets.
            const char* dir = CMap::s_unionSibling >= 0 ? CMap::s_unionDir[CMap::s_unionSea[index]] : CMap::mapName;
            SStrPrintf(path, sizeof(path), "World\\Maps\\%s\\%s_%d_%d.adt.blp", dir, dir,
                area.m_index.x, area.m_index.y);
            uint32_t size = 0;
            auto& source = Retail::SourceForPath(path);
            if (source.Handles(path) && source.CachedOriginalSize(path, size) && size >= 148) {
                CStatus status;
                tile.texture = TextureCreate(path, CGxTexFlags(GxTex_Linear, 0, 0, 0, 0, 0, 1), &status, 1);
            }
        }
        if (tile.texture) {
            auto* tex = TextureGetGxTex(tile.texture, 0, nullptr);
            // TextureCreate can return a solid error placeholder.
            if (tex && tex->m_width > 1 && tex->m_height > 1) return tex;
        }
#endif
        return nullptr;
    }
}

// Prepare the textured fallback for turns. Called after visible horizon
// draws so they always get first use of the four-request frame budget.
// Touch neighbours frequently enough to avoid the 300-frame eviction.
void TerrainHorizon::WarmHorizon(int cx, int cy) {
#if defined(WOWDECOMP_RETAIL_ASSETS)
    static Sweep scan;
    unsigned requests = 0;
    for (unsigned i = 0; i < 12 && requests < 2; ++i) {
        const unsigned col = cx + scan.x;
        const unsigned row = cy + scan.y;
        // The outer streaming window can span nine tiles in each
        // direction. Include the bordering tiles used by the horizon.
        scan.Advance(11);
        if (col >= 64 || row >= 64) continue;
        const unsigned index = row * 64 + col;
        auto* area = CMap::s_lowDetail.m_areas[index];
        if (!area || !area->m_indexCount) continue;
        auto& tile = horizonTiles[index];
        if (tile.tried) {
            tile.lastSeen = CWorld::frameCnt;
        } else {
            ++requests;
            HorizonTexture(*area);
        }
    }
#endif
}

const int16_t* TerrainHorizon::CoastHeights(int col, int row) {
    if (!activeFrame) return nullptr;
    if (unsigned(col) < 64 && unsigned(row) < 64) {
        auto* native = CMap::s_lowDetail.m_areas[row * 64 + col];
        if (native && native->m_bbox.t.z > 0.f) return native->m_heights;
    }
    auto* area = coast[OceanAtlas::Wrap(activeFrame->row + row, OceanAtlas::height)]
                      [OceanAtlas::Wrap(activeFrame->col + col, OceanAtlas::width)];
    return area ? area->m_heights : nullptr;
}

bool TerrainHorizon::MissingSurface(unsigned x, unsigned y) {
    if (x >= 1024 || y >= 1024) return false;
    const unsigned index = 64 * (y >> 4) + (x >> 4);
    const auto* area = CMap::s_lowDetail.m_areas[index];
    const auto& tile = horizonTiles[index];
    return NeedsFullDetail(area && area->m_indexCount, tile.tried, tile.texture != nullptr,
                           area && Covered(x, y, area->m_holes));
}

bool TerrainHorizon::TextureReady(const CMapAreaLow& area) {
    if (area.m_flags & skylineFlag) return false;
    const auto& tile = horizonTiles[64 * area.m_index.y + area.m_index.x];
    // Do not start loads here; RenderLowDetail owns the per-frame budget.
    return tile.texture && HorizonTexture(area);
}

// VERIFY: 3763adce auto
// OFFSET: 0x007C06E0
CMapAreaLow::CMapAreaLow() {
    this->m_sphere.r = 0.0f;
    this->m_index.x = 0;
    this->m_index.y = 0;
    this->m_horizonLink.m_prevLink = nullptr;
    this->m_horizonLink.m_next = nullptr;
    this->m_indexCount = 0;
    this->m_block = nullptr;
    this->m_flags = 0;
    this->m_heights = nullptr;
    this->m_holes = nullptr;
}

// VERIFY: 0b659a65 auto
// OFFSET: 0x007CC2C0
CMapLowDetail::CMapLowDetail() {
    this->m_data = nullptr;
    this->m_mapObjNames = nullptr;
    this->m_mapObjNameOffsets = nullptr;
    this->m_mapObjDefs = nullptr;
    this->m_mapObjDefCount = 0;
    this->m_areaOffsets = nullptr;
    memset(this->m_areas, 0, sizeof(this->m_areas));
}

// OFFSET: 0x007CBFE0
void CMapLowDetail::Purge() {
    if (this == &CMap::s_lowDetail) {
        ReleaseHorizonTiles();
        ReleaseCoastBlocks();
    }
    for (uint32_t i = 0; i < 4096; i++) {
        CMapAreaLow* areaLow = this->m_areas[i];

        if (areaLow) {
            if (areaLow->m_block) {
                CMap::s_vbbList.Release(areaLow->m_block);
            }

            this->m_areas[i]->m_block = nullptr;
        }
    }
}

// VERIFY: 3b80ddc7 manual
// OFFSET: 0x007CC0B0
void CMapLowDetail::CullHorizonAreas(const C3Vector* pos) {
    float y = -(pos->y - 17066.666f);
    float x = -(pos->x - 17066.666f) * 0.029999999f;
    int32_t row = CMath::fint_(x - 0.5f);
    y = y * 0.029999999f;
    int32_t col = CMath::fint_(y - 0.5f);
    int32_t radius = static_cast<int32_t>(static_cast<int64_t>(World::s_horizonFarClipScale * World::s_farClip * 0.030000001f));

    CullSkylines(col, row, radius);
    int32_t minCol = ((col - radius) >> 4) - 2;
    int32_t minRow = ((row - radius) >> 4) - 2;
    int32_t maxCol = ((col + radius) >> 4) + 2;
    int32_t maxRow = ((radius + row) >> 4) + 2;

    if (minRow < 0) {
        minRow = 0;
    }

    if (minCol < 0) {
        minCol = 0;
    }

    if (maxCol >= 64) {
        maxCol = 63;
    }

    if (maxRow >= 64) {
        maxRow = 63;
    }

    for (int32_t r = minRow; r <= maxRow; r++) {
        for (int32_t c = minCol; c <= maxCol; c++) {
            CMapAreaLow* area = this->m_areas[64 * r + c];

            if (!area || CWorldScene::FrustumCull(&area->m_bbox) || CWorldOcclusion::QueryVolumes(&area->m_sphere)) {
                continue;
            }

            if (World::s_farClip > 300.0f && CWorldOcclusion::QueryBuffer(&area->m_bbox, 40)) {
                continue;
            }

            CWorldScene::AddHorizonChunk(area);
        }
    }

    for (uint32_t i = 0; i < this->m_mapObjDefList.Count(); i++) {
        CMapObjDef* def = this->m_mapObjDefList.m_data[i];

        if (def->m_owner->m_isGroupLoaded && !CWorldScene::FrustumCull(&def->m_bbox) && !CWorldOcclusion::QueryVolumes(&def->m_sphere)) {
            CWorldScene::AddHorizonMapObjDef(def);
        }
    }
}

// VERIFY: ba76c774 manual
// OFFSET: 0x007CC310
void CMapLowDetail::Load(const char* mapPath, const char* mapName) {
    const bool skyline = this == &skylineSource;
    if (this == &CMap::s_lowDetail) LoadSkylines();
    char fileName[256];
    SFileImpl* file = nullptr;

    SStrPrintf(fileName, sizeof(fileName), "%s\\%s.wdl", mapPath, mapName);
    SFileOpenFile(fileName, &file);

    if (!file) {
        return;
    }

    uint32_t size = SFileGetFileSize(file, nullptr);
    this->m_data = static_cast<char*>(SMemAlloc(size, __FILE__, __LINE__, 0));
    SFileReadFile(file, this->m_data, size, nullptr, nullptr, 0);
    SFileCloseFile(file);

    uint32_t* chunk = reinterpret_cast<uint32_t*>(this->m_data + reinterpret_cast<uint32_t*>(this->m_data)[1] + 8);
    char* data = this->m_data + reinterpret_cast<uint32_t*>(this->m_data)[1] + 16;

    if (chunk[0] == 0x4D574D4F) {
        this->m_mapObjNames = data;
        uint32_t* mwid = reinterpret_cast<uint32_t*>(data + chunk[1]);
        this->m_mapObjNameOffsets = mwid + 2;
        uint32_t* modf = reinterpret_cast<uint32_t*>(reinterpret_cast<char*>(mwid) + mwid[1] + 8);
        this->m_mapObjDefs = reinterpret_cast<SMMapObjDef*>(modf + 2);
        this->m_mapObjDefCount = modf[1] >> 6;
        data = reinterpret_cast<char*>(modf + 2) + modf[1] + 8;
    }

    this->m_areaOffsets = reinterpret_cast<uint32_t*>(data);

    uint32_t index = 0;

    for (uint32_t y = 0; y < 1024; y += 16) {
        for (uint32_t x = 0; x < 1024; x += 16) {
            if (this->m_areaOffsets[index]) {
                char* mare = this->m_data + this->m_areaOffsets[index];
                CMapAreaLow* area = CMap::AllocAreaLow();
                if (!area) return;
                this->m_areas[index] = area;
                area->m_heights = reinterpret_cast<int16_t*>(mare + 8);
                uint32_t* next = reinterpret_cast<uint32_t*>(mare + reinterpret_cast<uint32_t*>(mare)[1] + 8);

                // The secondary skyline loader iterates foreign frames; only
                // the local WDL uses the current map's sample coordinates.
                if (auto const* frame = OceanFloor::Find(s_mapId); frame && this == &CMap::s_lowDetail) {
                    for (int i = 0; i < 545; ++i) {
                        int cell = i < 289 ? i : i - 289;
                        int stride = i < 289 ? 17 : 16;
                        int half = i < 289 ? 0 : 8;
                        area->m_heights[i] = int16_t(OceanFloor::Raised(*frame,
                            (x + cell % stride) * 16 + half, (y + cell / stride) * 16 + half, area->m_heights[i]));
                    }
                }
                int32_t minHeight = 100000;
                int32_t maxHeight = -100000;

                for (uint32_t i = 0; i < 545; i++) {
                    int32_t height = area->m_heights[i];

                    if (height > maxHeight) {
                        maxHeight = height;
                    }

                    if (height < minHeight) {
                        minHeight = height;
                    }
                }

                area->m_index.x = x >> 4;
                area->m_index.y = y >> 4;

                float top = 17066.666f - static_cast<float>(y) * 33.333332f;
                area->m_topLeft.x = top;
                area->m_bbox.t.x = top;

                float left = static_cast<float>(x) * -33.333332f + 17066.666f;
                area->m_topLeft.y = left;
                area->m_bbox.t.y = left;
                area->m_bbox.t.z = static_cast<float>(maxHeight);
                area->m_bbox.b.x = top - 533.33331f;
                area->m_bbox.b.y = left - 533.33331f;
                area->m_bbox.b.z = static_cast<float>(minHeight);

                area->m_sphere.c.x = (area->m_bbox.t.x + area->m_bbox.b.x) * 0.5f;
                area->m_sphere.c.y = (area->m_bbox.b.y + area->m_bbox.t.y) * 0.5f;
                area->m_sphere.c.z = 0.5f * (area->m_bbox.b.z + area->m_bbox.t.z);
                float dz = area->m_bbox.t.z - area->m_sphere.c.z;
                float dy = area->m_bbox.t.y - area->m_sphere.c.y;
                float dx = area->m_bbox.t.x - area->m_sphere.c.x;
                area->m_sphere.r = sqrtf(dx * dx + dy * dy + dz * dz);

                if (next[0] == 0x4D41484F) {
                    uint16_t* holes = reinterpret_cast<uint16_t*>(next + 2);
                    area->m_holes = holes;
                    area->m_indexCount = 0;

                    for (uint32_t row = 0; row < 16; row++) {
                        for (uint32_t bit = 0; bit < 16; bit++) {
                            if (!((1 << bit) & holes[row])) {
                                area->m_indexCount += 12;
                            }
                        }
                    }
                } else {
                    area->m_holes = nullptr;
                    area->m_indexCount = 3072;
                }
            }

            index++;
        }
    }

    // Only terrain silhouettes cross the seam. Never instantiate foreign WMOs.
    if (skyline) return;
    C3Vector center(17066.666f, 17066.666f, 0.0f);
    this->m_mapObjDefList.SetCount(this->m_mapObjDefCount);

    for (uint32_t i = 0; i < this->m_mapObjDefCount; i++) {
        SMMapObjDef* def = &this->m_mapObjDefs[i];
        CMapObjDef* mapObjDef = CMap::CreateMapObjDef(this->m_mapObjNames + this->m_mapObjNameOffsets[def->m_nameId], def, &center, false);

        if (!CMap::s_isStreamingMode) {
            CMapObj* mapObj = mapObjDef->m_owner;

            if (!mapObj->m_isGroupLoaded) {
                mapObj->WaitLoad();
            }

            uint32_t groupCount = mapObj->m_groupInfoCount;

            for (uint32_t group = 0; group < groupCount; group++) {
                if (!mapObj->IsGroupLoaded(group)) {
                    mapObj->ReadGroup(group);
                    mapObj->WaitLoadGroup(group);
                }
            }
        }

        mapObjDef->m_refCount++;
        this->m_mapObjDefList.m_data[i] = mapObjDef;
    }
}

// VERIFY: c20afbce manual
// OFFSET: 0x007D5E70
void CMap::RenderLowDetail(CMapAreaLow* area) {
    if (static_cast<int32_t>(area->m_indexCount) <= 0) {
        return;
    }

    g_theGxDevicePtr->RsPush();
    GxRsSet(GxRs_Fog, 1);
    GxRsSet(GxRs_DepthTest, 3);

    DayNight::DNInfo* info = DayNight::GetInfo();
    GxRsSet(GxRs_FogStart, 0.0f);
    const float fogEnd = TerrainHorizon::FogEnd(World::s_farClip,
        g_theGxDevicePtr->DeviceApi() == GxApi_Vulkan, g_horizonOnlyTiles);
    ++TerrainHorizon::drawn;
    const bool skyline = (area->m_flags & skylineFlag) != 0;
    // Use the same atlas artwork on either side of a frame edge. Native
    // terrain can keep its local surface within the scene detail radius.
    const auto& eye = CWorldScene::s_activeWorldView;
    const float dx = area->m_sphere.c.x - eye.x, dy = area->m_sphere.c.y - eye.y;
    const bool distant = skyline || dx * dx + dy * dy > World::s_farClip * World::s_farClip * .25f;
    CGxTex* diffuse = distant ? CoastTexture(*area) : nullptr;
    if (!diffuse && !skyline && fogEnd > 1.f) diffuse = HorizonTexture(*area);
    if (!diffuse && !distant) diffuse = CoastTexture(*area);
    if (diffuse) {
        ++TerrainHorizon::textured;
        g_theGxDevicePtr->RsSet(GxRs_Texture0, diffuse);
        g_theGxDevicePtr->RsSet(GxRs_Texture1, static_cast<void*>(nullptr));
        GxRsSet(GxRs_ColorOp0, GxTexOp_Mod2x);
        GxRsSet(GxRs_TextureCoord0, 0);
        GxRsSet(GxRs_TextureShader0, 1);
        GxRsSet(GxRs_BlendingMode, 0);
    }
    float fade = diffuse ? fogEnd * 2.0f : fogEnd;
    if (skyline || (activeFrame && TerrainHorizon::enabled && area->m_bbox.t.z > 0.f)) {
        // Keep the same distant haze on both sides of the transfer. The
        // normal untextured fallback is completely fogged after one yard.
        fade = World::s_horizonFarClipScale * World::s_farClip * (diffuse ? 1.15f : 1.f);
    }
    GxRsSet(GxRs_FogEnd, fade);
    CImVector color = info->m_fog.m_color;
    GxRsSet(GxRs_FogColor, *reinterpret_cast<int32_t*>(&color));
    GxRsSet(GxRs_Lighting, 0);

    if (!area->m_block) {
        CMap::s_vbbList.AcquireBlock(&area->m_block);
    }

    if (area->m_block) {
        CGxBuf* buf = area->m_block->m_buf;

        if (!buf->m_hasData || !buf->m_valid) {
            CMap::BuildLowDetailGridVertices(area, buf);
        }

        area->m_block->m_lastUsedFrame = CWorld::frameCnt;
        GxPrimVertexPtr(area->m_block->m_buf, GxVBF_PCT);
    } else {
        ++TerrainHorizon::streamed;
        CGxBuf* buf = g_theGxDevicePtr->BufStream(GxPoolTarget_Vertex, sizeof(CGxVertexPCT), 545);
        CMap::BuildLowDetailGridVertices(area, buf);
        GxPrimVertexPtr(buf, GxVBF_PCT);
    }

    uint32_t count;

    if (!(area->m_flags & 0x1) && area->m_indexCount == 3072) {
        GxRsSet(GxRs_Culling, 0);
        CGxBuf* indexBuf = CMap::lowDetailIndexBuf;

        if (!indexBuf->m_hasData || !indexBuf->m_valid) {
            CMap::BuildLowDetailGridIndices(nullptr, 0, CMap::lowDetailIndexBuf);
            indexBuf = CMap::lowDetailIndexBuf;
        }

        g_theGxDevicePtr->PrimIndexPtr(indexBuf);
        count = 3072;
    } else {
        GxRsSet(GxRs_Culling, 0);
        CGxBuf* indexBuf = g_theGxDevicePtr->BufStream(GxPoolTarget_Index, 2, area->m_indexCount);
        CMap::BuildLowDetailGridIndices(area->m_holes, 0, indexBuf);
        g_theGxDevicePtr->PrimIndexPtr(indexBuf);

        CGxBatch batch;
        batch.m_primType = GxPrim_Triangles;
        batch.m_start = 0;
        batch.m_count = area->m_indexCount;
        batch.m_minIndex = 0;
        batch.m_maxIndex = 544;
        g_theGxDevicePtr->Draw(&batch, 1);

        GxRsSet(GxRs_Culling, 1);
        indexBuf = g_theGxDevicePtr->BufStream(GxPoolTarget_Index, 2, 3072 - area->m_indexCount);
        CMap::BuildLowDetailGridIndices(area->m_holes, 1, indexBuf);
        g_theGxDevicePtr->PrimIndexPtr(indexBuf);
        count = 3072 - area->m_indexCount;
    }

    CGxBatch batch;
    batch.m_primType = GxPrim_Triangles;
    batch.m_start = 0;
    batch.m_count = count;
    batch.m_minIndex = 0;
    batch.m_maxIndex = 544;
    g_theGxDevicePtr->Draw(&batch, 1);

    g_theGxDevicePtr->RsPop();
    g_theGxDevicePtr->m_xforms[GxXform_Tex0].Identity();
}

// VERIFY: 894a0529 manual
// OFFSET: 0x007D5150
void CMap::BuildLowDetailGridVertices(CMapAreaLow* area, CGxBuf* buf) {
    CGxVertexPCT* vertex = reinterpret_cast<CGxVertexPCT*>(g_theGxDevicePtr->BufLock(buf));
    uint32_t index = 0;
    float x = area->m_topLeft.x;

    for (int32_t row = 0; row < 17; row++) {
        float y = area->m_topLeft.y;

        for (int32_t col = 0; col < 17; col++) {
            vertex->tc = C2Vector(TerrainHorizon::UV(col, false), TerrainHorizon::UV(row, false));
            vertex->p.x = x;
            vertex->p.y = y;
            const int shade = TerrainHorizon::Shade(area->m_heights, index);
            vertex->p.z = area->m_heights[index++];
            vertex->c = CImVector(shade - 8, shade + 3, shade, 255);
            vertex++;
            y -= 33.333332f;
        }

        x -= 33.333332f;
    }

    x = area->m_topLeft.x - 16.666666f;

    for (int32_t row = 0; row < 16; row++) {
        float y = area->m_topLeft.y - 16.666666f;

        for (int32_t col = 0; col < 16; col++) {
            vertex->p.x = x;
            vertex->p.y = y;
            vertex->tc = C2Vector(TerrainHorizon::UV(col, true), TerrainHorizon::UV(row, true));
            const int shade = TerrainHorizon::Shade(area->m_heights, index);
            vertex->p.z = area->m_heights[index++];
            vertex->c = CImVector(shade - 8, shade + 3, shade, 255);
            vertex++;
            y -= 33.333332f;
        }

        x -= 33.333332f;
    }

    g_theGxDevicePtr->BufUnlock(buf, 0);
    buf->m_hasData = 1;
}

// VERIFY: 7d2e0b07 manual
// OFFSET: 0x007D5240
void CMap::BuildLowDetailGridIndices(uint16_t* holes, int32_t pass, CGxBuf* buf) {
    uint16_t* indices = reinterpret_cast<uint16_t*>(g_theGxDevicePtr->BufLock(buf));
    uint32_t outer = 0;
    uint32_t inner = 289;

    for (uint32_t row = 0; row < 16; row++) {
        for (int32_t col = 0; col < 16; col++) {
            if (!holes || (pass ? (holes[row] & (1 << col)) != 0 : (holes[row] & (1 << col)) == 0)) {
                *indices++ = inner;
                *indices++ = outer + 1;
                *indices++ = outer;
                *indices++ = inner;
                *indices++ = outer + 18;
                *indices++ = outer + 1;
                *indices++ = inner;
                *indices++ = outer + 17;
                *indices++ = outer + 18;
                *indices++ = inner;
                *indices++ = outer;
                *indices++ = outer + 17;
            }

            outer++;
            inner++;
        }

        outer++;
    }

    g_theGxDevicePtr->BufUnlock(buf, 0);
    buf->m_hasData = 1;
}

// VERIFY: f803b515 manual
// OFFSET: 0x007CC770
void CMapLowDetail::Unload() {
    if (this == &CMap::s_lowDetail) activeFrame = nullptr;
    // Seamless swaps can bypass PurgeMaps. Vertex blocks point back to their
    // owning area, so detach them before freeing any areas.
    this->Purge();
    for (uint32_t i = 0; i < 4096; i++) {
        if (this->m_areas[i]) {
            CMap::FreeAreaLow(this->m_areas[i]);
            this->m_areas[i] = nullptr;
        }
    }

    for (uint32_t i = 0; i < this->m_mapObjDefList.m_count; i++) {
        this->m_mapObjDefList.m_data[i]->m_refCount--;
        CMap::PurgeMapObjDef(this->m_mapObjDefList.m_data[i]);
    }

    this->m_mapObjDefList.m_count = 0;
    this->m_mapObjNames = nullptr;
    this->m_mapObjNameOffsets = nullptr;
    this->m_mapObjDefs = nullptr;
    this->m_mapObjDefCount = 0;
    this->m_areaOffsets = nullptr;

    if (this->m_data) {
        SMemFree(this->m_data, nullptr, 0, 0);
        this->m_data = nullptr;
    }
}
