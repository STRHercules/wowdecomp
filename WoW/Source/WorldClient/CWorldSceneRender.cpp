#include "Engine/Source/Base/FrameBudget.h"
#include "RigidLayer.h"
#include "Engine/Source/Gx/GxRigid.h"
#include "Engine/Source/Base/SwapProfile.h"
#include "Engine/Source/Model2/WorldDoodads.h"

#include "Engine/Source/Gx/GxRecording.h"
#include "WoW/Source/WorldClient/TerrainStreamRadius.h"
#include "WoW/Source/WorldClient/TerrainHorizon.h"
#include <chrono>
#include <cstring>
#include <optional>
#include <cfloat>
#include "CWorldSceneRender.h"
#include "GroundProbe.h"
#include "WoW/Source/WorldClient/Map.h"
#include "WoW/Source/WorldClient/World.h"
#include "WoW/Source/WorldClient/HD/SeaSwell.h"
#include "Engine/Source/Gx/Gx.h"
#include "Engine/Source/Gxu/GxuScene.h"
#include "Engine/Source/Gx/CGxDevice/CGxDevice.h"
#include "Engine/Source/Model2/M2Scene.h"
#include "Engine/Source/ShaderEffect/ShaderEffect.h"
#include "Engine/Source/Tempest/CMath.h"
#include "WoW/Source/LiquidSystem/Liquid.h"
#include "WoW/Source/Object/ObjectClient/Unit_C.h"
#include "WoW/Source/UIUtil/Camera.h"
#include "WoW/Source/UIUtil/Cursor.h"
#include "WoW/Source/Ui/WorldFrame.h"
#include "WoW/Source/WorldClient/CPortalView.h"
#include "WoW/Source/WorldClient/CWorldOcclusion.h"
#include "WoW/Source/WorldClient/DayNight.h"
#include "WoW/Source/WorldClient/DayNight__DNInfo.h"
#include "WoW/Source/WorldClient/DetailDoodad.h"
#include "WoW/Source/WorldClient/MapEntity.h"
#include "WoW/Source/WorldClient/MapObj.h"
#include "WoW/Source/WorldClient/MapObjDef.h"
#include "WoW/Source/WorldClient/MapRenderChunk.h"
#include "WoW/Source/WorldClient/MapWeather.h"
#include "WoW/Source/WorldClient/ShadowQuery.h"
#include "WoW/Source/WorldClient/SortTable.h"
#include "Engine/Source/Gx/CGxMatrixStack.h"
#include "Engine/Source/ShaderEffect/ShadowCache.h"
#include "Engine/Source/Tempest/C44Matrix.h"
#include <cmath>
#include <cstdlib>
#include "Engine/Source/ConsoleBase/ConsoleVar.h"
#include "Engine/Source/ConsoleBase/Types.h"
#include <cstring>
#include <vector>
#include "Engine/Source/BlizzardCore/SFile2-Core.h"
#include "Engine/Source/Storm/H/storm.h"
#include "WoW/Source/DB/DBClient/DBClient.h"
#include "WoW/Source/WorldClient/CChunkLiquid.h"
#include "WoW/Source/WorldClient/LiquidEnvironment.h"
#include "WoW/Source/WorldClient/LiquidWaveManager.h"
#include "WoW/Source/ObjectMgrClient/ObjectMgrClient.h"

// Not in the original: EsteriaWoW seamless ocean. oceanMaps lists the maps whose sea is at z 0 as "map[:sibling]";
// the sibling is the other map of the same coordinate frame (a continent and its sea map), which the server hands
// players to in the cells it owns. On those maps:
//  - horizon water: every ADT cell within the far clip that the map has no tile for (an empty WDT slot, or outside
//    the 64 x 64 frame) is drawn as ocean with the game's ocean material (so the HD water shader too), so the sea
//    never visibly ends;
//  - invisible barrier: the player (or the vehicle they drive) cannot move into a cell that neither the map nor its
//    sibling has a tile for (SeamlessOceanBlocks, from CMovement_C::CollideRequestMove).
static CVar* OceanMapsCVar() {
    static CVar* s_maps = CVar::Register("oceanMaps", "Seamless ocean maps (sea level z 0) as map[:sibling]: horizon "
        "water where they have no tile, and no moving into cells neither map has", 0, "0:1461 1:1462 571:1463 1461:0 1462:1 1463:571 1464 1465 1466 1467 1468 1470 1471",
        nullptr, CATEGORY_GRAPHICS, false, nullptr, false);
    return s_maps;
}

// True when `map` is an ocean map; sibling = its sibling map ID, or -1.
static bool OceanMapEntry(uint32_t map, int32_t* sibling) {
    const char* text = OceanMapsCVar()->m_stringValue.m_str;
    char* end;

    for (long id = strtol(text, &end, 10); end != text; text = end, id = strtol(text, &end, 10)) {
        long other = -1;

        if (*end == ':') {
            text = end + 1;
            other = strtol(text, &end, 10);
        }

        if (static_cast<uint32_t>(id) == map) {
            *sibling = static_cast<int32_t>(other);
            return true;
        }
    }

    return false;
}

static bool OceanMap(int32_t* sibling) {
    return OceanMapEntry(ClntObjMgrGetMapID(), sibling);
}

bool SeamlessOceanMap() {
    int32_t sibling;
    return OceanMapEntry(s_mapId, &sibling);
}

int32_t SeamlessOceanSibling(uint32_t map) {
    int32_t sibling = -1;
    return OceanMapEntry(map, &sibling) ? sibling : -1;
}

// Whether the sibling map's WDT has a tile in the cell (its MAIN flags, read once per sibling).
static bool SiblingHasTile(int32_t sibling, int32_t row, int32_t col) {
    static int32_t s_loaded = -2;
    static uint8_t s_tiles[4096];

    if (sibling != s_loaded) {
        s_loaded = sibling;
        memset(s_tiles, 0, sizeof(s_tiles));
        MapRec* rec = sibling >= 0 ? g_mapDB.GetRecord(sibling) : nullptr;
        char name[256];
        SFileImpl* file = nullptr;

        if (rec) {
            SStrPrintf(name, sizeof(name), "World\\Maps\\%s\\%s.wdt", rec->m_directory, rec->m_directory);
            SFileOpenFile(name, &file);
        }

        if (file) {
            std::vector<uint8_t> data(SFileGetFileSize(file, nullptr));
            SFileReadFile(file, data.data(), static_cast<uint32_t>(data.size()), nullptr, nullptr, 0);
            SFileCloseFile(file);

            for (size_t at = 0; at + 8 <= data.size();) {
                uint32_t tag = *reinterpret_cast<uint32_t*>(&data[at]);
                uint32_t size = *reinterpret_cast<uint32_t*>(&data[at + 4]);

                if (tag == 0x4D41494E && at + 8 + 4096 * 8 <= data.size()) { // 'MAIN'
                    for (int32_t i = 0; i < 4096; i++) {
                        s_tiles[i] = data[at + 8 + i * 8] & 1;
                    }
                }

                at += 8 + size;
            }
        }
    }

    return s_tiles[64 * row + col] != 0;
}

static bool OceanCellOpen(int32_t sibling, float x, float y) {
    constexpr float kTile = 1600.0f / 3.0f;
    int32_t row = static_cast<int32_t>(floorf((17066.666f - x) / kTile));
    int32_t col = static_cast<int32_t>(floorf((17066.666f - y) / kTile));

    if (row < 0 || row >= 64 || col < 0 || col >= 64) {
        return false;
    }

    return (CMap::m_areaInfo[64 * row + col].m_flags & 1) || SiblingHasTile(sibling, row, col);
}

bool SeamlessOceanBlocks(const C3Vector& from, const C3Vector& to) {
    int32_t sibling;

    // Someone already in a closed cell (a teleport) may move, so they are never stuck.
    return OceanMap(&sibling) && !OceanCellOpen(sibling, to.x, to.y) && OceanCellOpen(sibling, from.x, from.y);
}

// The empty cells' geometry in the liquid system's own vertex layout (as CChunkLiquid::BuildVertices fills it: world
// positions, wave coordinates 0.06 x position, depth coordinate), so the ocean material and the HD water shader draw
// it exactly like a tile's ocean. Rebuilt every frame from the cell list.
class OpenOceanGeomFactory : public Liquid::IGeomFactory {
    public:
    struct Rect { float x, y, sizeX, sizeY; };
    std::vector<Rect> m_cells;

    // Keep waves around islands right up to the low-detail coastline.
    // Only fully submerged cells qualify. Merge adjacent cells into strips.
    void AddWater(float x, float y, const int16_t* heights) {
        constexpr float tile = 1600.f / 3.f;
        constexpr float step = tile / 16;
        if (m_cells.size() >= 16383) return;
        if (!heights) {
            m_cells.push_back({x, y, tile, tile});
            return;
        }
        for (int r = 0; r < 16; ++r) {
            int start = -1;
            for (int c = 0; c <= 16; ++c) {
                const auto* h = heights + 17 * r + c;
                const bool wet = c < 16 && h[0] <= 0 && h[1] <= 0 && h[17] <= 0 && h[18] <= 0 &&
                    heights[289 + 16 * r + c] <= 0;
                if (wet && start < 0) start = c;
                if (!wet && start >= 0) {
                    if (m_cells.size() >= 16383) return;
                    m_cells.push_back({x - r * step, y - start * step, step, (c - start) * step});
                    start = -1;
                }
            }
        }
    }

    // Aetheria: cells in blocks of one sixteenth of a tile; blocks within `range` of (px, py) in 8 x 8 pieces.
    void Refine(float px, float py, float range) {
        constexpr float block = 1600.f / 3.f / 16;
        constexpr float fine = block / 8;
        static std::vector<Rect> s_coarse;
        s_coarse.swap(m_cells);
        m_cells.clear();
        for (const Rect& r : s_coarse) {
            const int nx = static_cast<int>(r.sizeX / block + 0.5f);
            const int ny = static_cast<int>(r.sizeY / block + 0.5f);
            const float dx = px > r.x ? px - r.x : (px < r.x - r.sizeX ? r.x - r.sizeX - px : 0.0f);
            const float dy = py > r.y ? py - r.y : (py < r.y - r.sizeY ? r.y - r.sizeY - py : 0.0f);
            if (dx * dx + dy * dy >= range * range) {
                if (m_cells.size() < 16383) m_cells.push_back(r);
                continue;
            }
            for (int i = 0; i < nx; ++i) {
                for (int j = 0; j < ny; ++j) {
                    const float x = r.x - i * block, y = r.y - j * block;
                    const float ex = px > x ? px - x : (px < x - block ? x - block - px : 0.0f);
                    const float ey = py > y ? py - y : (py < y - block ? y - block - py : 0.0f);
                    if (ex * ex + ey * ey >= range * range) {
                        if (m_cells.size() < 16383) m_cells.push_back({x, y, block, block});
                        continue;
                    }
                    for (int a = 0; a < 8; ++a)
                        for (int b = 0; b < 8; ++b)
                            if (m_cells.size() < 16383) m_cells.push_back({x - a * fine, y - b * fine, fine, fine});
                }
            }
        }
    }

    void Release() override {
    }

    void Purge() override {
    }

    bool SetTransform(C44Matrix* transform) override {
        return true; // vertices are already in world space
    }

    void GetBuffers(EGxVertexBufferFormat format, CGxBuf** vertexBuf, CGxBuf** indexBuf, CGxBatch* batch) override {
        uint32_t count = static_cast<uint32_t>(this->m_cells.size());
        uint32_t stride = GxVertexSize(format);
        *vertexBuf = g_theGxDevicePtr->BufStream(GxPoolTarget_Vertex, stride, count * 4);
        *indexBuf = g_theGxDevicePtr->BufStream(GxPoolTarget_Index, 2, count * 6);
        char* data = g_theGxDevicePtr->BufLock(*vertexBuf);
        uint16_t* index = reinterpret_cast<uint16_t*>(g_theGxDevicePtr->BufLock(*indexBuf));

        DepthCoordTable* depthCoords = CMap::GetDepthCoordTable(2);
        float deep = depthCoords ? (*depthCoords)[255] : 0.0f;
        bool hasNormal = GxVertexHasAttrib(format, GxVA_Normal);
        bool hasColor = GxVertexHasAttrib(format, GxVA_Color0);
        bool hasTex0 = GxVertexHasAttrib(format, GxVA_TexCoord0);
        bool hasTex1 = GxVertexHasAttrib(format, GxVA_TexCoord1);

        for (uint32_t cell = 0; cell < count; cell++) {
            const Rect& corner = this->m_cells[cell];

            for (uint32_t k = 0; k < 4; k++) {
                char* v = data + (cell * 4 + k) * stride;
                C3Vector pos(corner.x - (k & 1 ? corner.sizeX : 0.0f), corner.y - (k & 2 ? corner.sizeY : 0.0f), 0.0f);
                *reinterpret_cast<C3Vector*>(v + GxVertexAttribOffset(format, GxVA_Position)) = pos;

                if (hasNormal) {
                    *reinterpret_cast<C3Vector*>(v + GxVertexAttribOffset(format, GxVA_Normal)) = C3Vector(0, 0, 1);
                }

                if (hasColor) {
                    *reinterpret_cast<uint32_t*>(v + GxVertexAttribOffset(format, GxVA_Color0)) = 0xFFFFFFFF;
                }

                if (hasTex0) {
                    *reinterpret_cast<C2Vector*>(v + GxVertexAttribOffset(format, GxVA_TexCoord0)) =
                        C2Vector(0.060000002f * pos.x, 0.060000002f * pos.y);
                }

                if (hasTex1) {
                    *reinterpret_cast<C2Vector*>(v + GxVertexAttribOffset(format, GxVA_TexCoord1)) = C2Vector(0.0f, deep);
                }
            }

            uint16_t base = static_cast<uint16_t>(cell * 4);
            *index++ = base;
            *index++ = static_cast<uint16_t>(base + 1);
            *index++ = static_cast<uint16_t>(base + 2);
            *index++ = static_cast<uint16_t>(base + 2);
            *index++ = static_cast<uint16_t>(base + 1);
            *index++ = static_cast<uint16_t>(base + 3);
        }

        g_theGxDevicePtr->BufUnlock(*vertexBuf, 0);
        g_theGxDevicePtr->BufUnlock(*indexBuf, 0);
        (*vertexBuf)->m_hasData = 1;
        (*indexBuf)->m_hasData = 1;
        batch->m_primType = GxPrim_Triangles;
        batch->m_start = 0;
        batch->m_count = count * 6;
        batch->m_minIndex = 0;
        batch->m_maxIndex = count * 4 - 1;
    }
};

// Queues the empty cells as one ocean liquid instance (like CChunkLiquid::Batch); drawn in the liquid pass.
static void RenderOpenOcean() {
    static OpenOceanGeomFactory s_factory;
    static Liquid::CInstance* s_instance;
    const C3Vector& eye = CWorldScene::s_activeWorldView;

    // Below the surface the quads would hide the sea floor from underneath; real water covers that case.
    int32_t sibling;

    if (eye.z < 0.0f || !CWorldScene::s_liquidRenderer || !(CWorld::enables & Enable_Water)
        || !CChunkLiquid::s_waveManager || !OceanMap(&sibling)) {
        return;
    }

    constexpr float kTile = 1600.0f / 3.0f;
    constexpr float kOrigin = 17066.666f;
    const int32_t reach = static_cast<int32_t>(World::s_farClip / kTile) + 1;
    const int32_t eyeRow = static_cast<int32_t>(floorf((kOrigin - eye.x) / kTile));
    const int32_t eyeCol = static_cast<int32_t>(floorf((kOrigin - eye.y) / kTile));

    // 16-bit indices: 4 vertices per cell. shortcut: far clips above ~16 km would need a 32-bit index buffer.
    if ((2 * reach + 1) * (2 * reach + 1) * 4 > 65535) {
        return;
    }

    s_factory.m_cells.clear();

    for (int32_t row = eyeRow - reach; row <= eyeRow + reach; row++) {
        for (int32_t col = eyeCol - reach; col <= eyeCol + reach; col++) {
            bool inFrame = row >= 0 && row < 64 && col >= 0 && col < 64;

            if (!inFrame || !(CMap::m_areaInfo[64 * row + col].m_flags & 1) ||
                !CMap::GetLoadedArea(col, row)) {
                s_factory.AddWater(kOrigin - row * kTile, kOrigin - col * kTile, TerrainHorizon::CoastHeights(col, row));
            }
        }
    }

    if (s_factory.m_cells.empty()) {
        return;
    }

    // Aetheria: a flat quad cannot swell. Cut the cells near the player down to the tiles' own 4.17 yard spacing.
    SeaSwell::Update();
    if (SeaSwell::WaterOn() && SeaSwell::Get().size > 0.0f && s_factory.m_cells.size() < 2000) {
        s_factory.Refine(SeaSwell::Get().x, SeaSwell::Get().y, SeaSwell::kFadeEnd);
    }

    if (!s_instance) {
        s_instance = Liquid::CInstance::Create();
        s_instance->m_geomFactory = &s_factory;
        s_instance->m_environment = Liquid::CClientEnvironment::Create(0);
    }

    // Looked up every frame: banks and the shared wave manager are rebuilt with the world.
    s_instance->m_material = Liquid::CMaterialBank::GetMaterial(2); // LiquidType 2: ocean
    s_instance->m_settings = Liquid::CSettingsBank::GetSettings(2);
    s_instance->m_waveManager = CChunkLiquid::s_waveManager;
    CChunkLiquid::s_waveManager->PrepareRenderTransform(World::GetCamPos());
    s_instance->m_bounds.c = C3Vector(eye.x, eye.y, 0.0f);
    s_instance->m_bounds.r = World::s_farClip * 1.5f;

    if (s_instance->m_material && s_instance->m_settings) {
        CWorldScene::s_liquidRenderer->Draw(s_instance);
    }
}

// VERIFY: 78b69e1a manual
// OFFSET: 0x007D5610
void CWorldScene::RenderCollisionDebug() {
    if (!CMap::debugVertexArray.Count()) {
        return;
    }

    g_theGxDevicePtr->RsPush();
    GxRsSet(GxRs_PolygonOffset, 1.0f);

    C44Matrix matrix;
    matrix.Translate(C3Vector(-CWorldScene::s_activeWorldView.x, -CWorldScene::s_activeWorldView.y, -CWorldScene::s_activeWorldView.z));
    g_theGxDevicePtr->XformPushAndSet(GxXform_World, matrix);

    GxRsSet(GxRs_BlendingMode, 2);
    GxUpdateAlphaRef(GxRs_AlphaRef);
    GxRsSet(GxRs_Lighting, 0);
    GxRsSet(GxRs_DepthWrite, 0);
    GxRsSet(GxRs_DepthTest, 0);
    GxRsSet(GxRs_Culling, 0);

    CGxVertexPC* vertices = CMap::debugVertexArray.m_data;
    GxPrimVertexPtr(CMap::debugVertexArray.Count(), &vertices->p, sizeof(CGxVertexPC), nullptr, 0, &vertices->c, sizeof(CGxVertexPC), nullptr, 0, nullptr, 0);
    GxPrimIndexPtr(CMap::debugIndexArray.Count(), CMap::debugIndexArray.m_data);

    CGxBatch batch;
    batch.m_count = CMap::debugIndexArray.Count();
    batch.m_maxIndex = CMap::debugVertexArray.Count() - 1;
    batch.m_primType = GxPrim_Triangles;
    batch.m_start = 0;
    batch.m_minIndex = 0;
    g_theGxDevicePtr->Draw(&batch, 1);

    GxXformPop(GxXform_World);
    g_theGxDevicePtr->RsPop();
}

// VERIFY: cd492c82 manual
// OFFSET: 0x0079A870
void CWorldScene::Render(const C3Vector& cameraPos, float time) {
    FrameBudget::Scope stage(FrameBudget::Setup);
    if (!CWorldScene::s_viewerMapObjDef) {
        CWorldScene::ComputeExteriorSortDistances();
    }

    CWorldScene::UpdateViewerLiquid();
    g_theGxDevicePtr->RsPush();
    g_theGxDevicePtr->XformPush(GxXform_World);

    CWorldScene::s_unused_CD8774 = 0;
    GroundDepth::Begin(g_theGxDevicePtr->DeviceApi() == GxApi_Vulkan &&
        !CWorldScene::s_viewerMapObjDef && World::s_farClip >= 3500.f);
    CWorldScene::s_chunksRendered = 0;
    CWorldScene::nDoodadsRendered = 0;
    CWorldScene::s_unused_CD8624 = 0;
    CWorldScene::frustumStack[CWorldScene::frustumIndex].CalcPlanesFromCorners(CWorldScene::s_frustumCorners);
    CWorldScene::s_occlusionFarDepth = World::s_farClip - 33.333332f;
    CWorldScene::s_hasPendingExteriorGroups = CWorldScene::sortTable.m_pendingExteriorGroupList.Head() != nullptr;

    CGCamera* camera = CGWorldFrame::GetActiveCamera();
    CWorldScene::s_fogFovPadding = CWorld::farFog / cosf(camera->FOV() * 0.5f) - CWorld::farFog;

    World::UpdateObjectFadeouts();
    CMapRenderChunk::UpdatePools();
    CMapObj::UpdatePools();
    CDetailDoodad::UpdatePools();
    memset(CWorldScene::s_clipBufferMask, 0, sizeof(CWorldScene::s_clipBufferMask));

    for (uint32_t i = 0; i < sizeof(CWorldScene::s_clipBuffer) / sizeof(CWorldScene::s_clipBuffer[0]); i++) {
        CWorldScene::s_clipBuffer[i] = -1000000.0f;
    }

    std::optional<SwapProfile::Scope> cull(std::in_place, SwapProfile::CULL);
    stage.Set(FrameBudget::Cull);
    WorldDoodads::placements.clear();
    CWorldOcclusion::ClearVolumes();
    CWorldScene::AddWorldOccluders();

    if (CWorldScene::s_viewerMapObjDef) {
        CWorldScene::s_cullPassStamp++;

        if (CWorldScene::s_viewerMovedMapObjDef) {
            CWorldScene::s_viewerMovedMapObjDef->RenderWithCallback(&CWorldScene::s_viewerMovedMapObjGroups);
            CWorldScene::s_unk_ADF570.m_rect.minX = FLT_MAX;
            CWorldScene::s_unk_ADF570.m_rect.minY = FLT_MAX;
            CWorldScene::s_unk_ADF570.m_verts = nullptr;
            CWorldScene::s_unk_ADF570.m_rect.maxX = -FLT_MAX;
            CWorldScene::s_unk_ADF570.m_vertCount = 0;
            CWorldScene::s_unk_ADF570.m_rect.maxY = -FLT_MAX;
            CWorldScene::frustumPortalView.m_verts = nullptr;
            CWorldScene::frustumPortalView.m_vertCount = 0;
            CWorldScene::s_unk_ADF570.m_maxViewDepth = -1.0f;
            CWorldScene::frustumPortalView.m_rect.minX = FLT_MAX;
            CWorldScene::frustumPortalView.m_rect.minY = FLT_MAX;
            CWorldScene::frustumPortalView.m_rect.maxX = -FLT_MAX;
            CWorldScene::frustumPortalView.m_rect.maxY = -FLT_MAX;
            CWorldScene::frustumPortalView.m_maxViewDepth = -1.0f;
            CWorldScene::s_exteriorPortalViews.SetCount(0);
            CWorldScene::s_portalViews.SetCount(0);
        }

        CWorldScene::s_viewerMapObjDef->RenderWithCallback(&CWorldScene::s_viewerMapObjGroups);

        if (CWorldScene::frustumPortalView.m_maxViewDepth < 0.0f) {
            CWorldScene::sortTable.Clear();
        } else {
            CWorldScene::s_occlusionNearDepth = CWorldScene::frustumPortalView.m_maxViewDepth + 33.333332f;
            CWorldScene::CullSortTable(&CWorldScene::frustumPortalView.m_rect);
        }

        CRect fullRect = { 0.0f, 0.0f, 1.0f, 1.0f };
        CWorldScene::CullThroughPortal(&fullRect);
    } else {
        CWorldScene::s_cullPassStamp++;
        CRect fullRect = { 0.0f, 0.0f, 1.0f, 1.0f };
        CWorldScene::s_unk_ADF570.m_rect = fullRect;
        CWorldScene::s_unk_ADF570.m_maxViewDepth = 0.0f;
        CWorldScene::s_unk_ADF570.m_vertCount = 0;
        CWorldScene::frustumPortalView.m_rect = fullRect;
        CWorldScene::frustumPortalView.m_maxViewDepth = 0.0f;
        CWorldScene::s_occlusionNearDepth = -10000.0f;
        CWorldScene::frustumPortalView.m_vertCount = 0;
        CWorldScene::CullSortTable(&CWorldScene::frustumPortalView.m_rect);
    }

    {
        SwapProfile::Scope groups(SwapProfile::CULLGROUPS);
        CWorldScene::CullMapObjDefGroup();
    }
    {
        SwapProfile::Scope models(SwapProfile::CULLMODELS);
        CWorldScene::UpdateSortedModels();
    }
    CWorldScene::sortTable.m_pendingExteriorGroupList.UnlinkAll();
    cull.reset();
    stage.Set(FrameBudget::Clear);

    DayNight::DNInfo* info = DayNight::GetInfo();
    CImVector clearColor;

    if (!g_theGxDevicePtr->MasterEnable(GxMasterEnable_PolygonFill)) {
        clearColor.b = 0x00;
        clearColor.g = 0x00;
        clearColor.r = 0x00;
        clearColor.a = 0xFF;
    } else if (CWorldScene::s_unk_ADF570.m_maxViewDepth < 0.0f) {
        clearColor = info->m_fogInterior.m_color;
    } else if (s_liquidTypeId || (!info->m_showSky && DayNight::GetFogOverride())) {
        clearColor = info->m_fog.m_color;
    } else {
        clearColor.b = 0x00;
        clearColor.g = 0x00;
        clearColor.r = 0x00;
        clearColor.a = 0x00;
    }

    GxSceneClear(GxBufferBit_Color | GxBufferBit_Depth, clearColor);
    CWorldScene::s_unk_B2EB68.Render();

    if (CWorldScene::camTargetEntity) {
        C3Vector position = C3Vector(CWorldScene::camTargetEntity->m_position.x, CWorldScene::camTargetEntity->m_position.y, CWorldScene::camTargetEntity->m_position.z + 2.0f);
        CWorldScene::BuildViewMatrices(position);
    } else {
        CWorldScene::BuildViewMatrices(CWorldScene::s_activeWorldView);
    }

    CM2Scene* scene = World::s_m2Scene;

    if (scene) {
        SwapProfile::Scope profile(SwapProfile::ANIMATE);
        FrameBudget::Scope part(FrameBudget::Animate);
        scene->m_flags |= 0x1;
        scene->AdvanceTime(static_cast<uint32_t>(CMath::fint_(time * 1000.0f)));
        WorldDoodads::Prepare();
        scene->Animate(cameraPos);
        WorldDoodads::placements.clear();
        scene->m_flags &= ~0x1;
    }

    CGUnit_C::UpdateMissileTrajectoryTargeting();
    {
        SwapProfile::Scope profile(SwapProfile::SHADOWS);
        FrameBudget::Scope part(FrameBudget::Shadows);
        CShadowQuery::Update();
    }
    CShaderEffect::UpdateProjMatrix();
    CWorldScene::ApplyFogState();
    stage.Set(FrameBudget::Setup);
    // Only reuse the opaque outdoor layer. Do not reproject across camera
    // changes. Limit lighting, animated materials and streaming latency even
    // when the camera stays completely still.
    using Clock = std::chrono::steady_clock;
    static Clock::time_point refreshed;
    static bool valid = false;
    static unsigned age = 0;
    static C44Matrix previousView, previousProjection;
    static C3Vector previousEye;
    static CBoundingBox previousViewport;
    static int32_t previousMap = -1;
    static uint32_t previousChunks = 0;
    static uint64_t previousFlags = 0;
    static bool stable = false;
    const auto& viewStack = g_theGxDevicePtr->m_xforms[GxXform_View];
    const auto& view = viewStack.m_mtx[viewStack.m_level];
    const auto& projection = g_theGxDevicePtr->m_projection;
    const auto& viewport = g_theGxDevicePtr->m_viewport;
    const bool eligible = GxRecording::reuseWorld && g_theGxDevicePtr->DeviceApi() == GxApi_Vulkan &&
        !s_viewerMapObjDef && !s_liquidTypeId && !s_highlightedObjectGuid.m_guid &&
        !(CWorld::enables & (Enable_ShowNormals | Enable_Portals)) &&
        (CWorld::enables & Enable_MapObjs) && (CWorld::enables & Enable_Chunks) &&
        s_chunksRendered >= 1024 && CMap::enableTerrainShaderVertex;
    GroundDepth::View survey{};
    if (GroundDepth::collecting && eligible) {
        const auto transform = view * g_theGxDevicePtr->m_projNative;
        static_assert(sizeof transform == sizeof survey.m);
        std::memcpy(survey.m, &transform, sizeof transform);
        survey.left = viewport.m_x.m_l;
        survey.right = viewport.m_x.m_h;
        survey.top = 1.f - viewport.m_y.m_h;
        survey.bottom = 1.f - viewport.m_y.m_l;
        survey.minZ = viewport.m_z.m_l;
        survey.maxZ = viewport.m_z.m_h;
    }
    const bool same = eligible && stable && previousMap == s_mapId && previousChunks == s_chunksRendered &&
        previousFlags == CWorld::enables &&
        !std::memcmp(&previousEye, &s_activeWorldView, sizeof previousEye) &&
        !std::memcmp(&previousView, &view, sizeof view) &&
        !std::memcmp(&previousProjection, &projection, sizeof projection) &&
        !std::memcmp(&previousViewport, &viewport, sizeof viewport);
    GxRecording::cameraChanged = eligible && stable && previousMap == s_mapId &&
        (std::memcmp(&previousEye, &s_activeWorldView, sizeof previousEye) ||
         std::memcmp(&previousView, &view, sizeof view) ||
         std::memcmp(&previousProjection, &projection, sizeof projection));
    GxRecording::restored = same && valid && age < 5 &&
        Clock::now() - refreshed < std::chrono::milliseconds(150) && GxRecording::WorldLayer(true);
    RigidDepth::Start(GxRecording::restored);
    g_previousWorldRestored = GxRecording::restored;
    stable = eligible;
    if (eligible && !same) {
        previousMap = s_mapId;
        previousFlags = CWorld::enables;
        previousChunks = s_chunksRendered;
        previousEye = s_activeWorldView;
        previousView = view;
        previousProjection = projection;
        previousViewport = viewport;
    }
    if (GxRecording::restored) {
        ++age;
        ++GxRecording::reused;
    } else {
        valid = false;
    }

    {
        SwapProfile::Scope profile(SwapProfile::TERRAIN);
        FrameBudget::Scope part(FrameBudget::Terrain);
        if (GxRecording::restored) CWorldScene::RenderChunks();
        else GxRecording::terrain.Run(g_theGxDevicePtr->DeviceApi() == GxApi_Vulkan, GxRecording::sceneMode,
            [] { CWorldScene::RenderChunks(); });
    }
    {
        SwapProfile::Scope profile(SwapProfile::OCEAN);
        FrameBudget::Scope part(FrameBudget::Ocean);
        RenderOpenOcean();
    }
    {
        SwapProfile::Scope profile(SwapProfile::BUILDINGS);
        FrameBudget::Scope part(FrameBudget::Buildings);
        if (GxRecording::restored) CWorldScene::RenderMapObjDefGroups();
        else GxRecording::buildings.Run(g_theGxDevicePtr->DeviceApi() == GxApi_Vulkan, GxRecording::mode,
            [] { CWorldScene::RenderMapObjDefGroups(); });
    }
    stage.Set(FrameBudget::Depth);
    if (GroundDepth::collecting && eligible) GroundDepth::Capture(survey,
        {s_activeWorldView.x, s_activeWorldView.y, s_activeWorldView.z});
    GroundDepth::collecting = false;
    if (same && !GxRecording::restored && GxRecording::WorldLayer(false)) {
        valid = true;
        refreshed = Clock::now();
        age = 0;
        ++GxRecording::captures;
    }
    if (valid && GxRigid::enabled && World::s_farClip >= 3500.f)
        RigidDepth::Layer(GxRecording::restored);
    {
        SwapProfile::Scope profile(SwapProfile::HORIZON);
        FrameBudget::Scope part(FrameBudget::Horizon);
        CWorldScene::RenderHorizon();
        if (GxRecording::restored && TerrainHorizon::enabled && World::s_farClip >= 3500.f) {
            TerrainHorizon::WarmHorizon(int((17066.666f - s_activeWorldView.y) * .001875f),
                                        int((17066.666f - s_activeWorldView.x) * .001875f));
        }
    }
    GxRecording::restored = false;

    std::optional<SwapProfile::Scope> sky(std::in_place, SwapProfile::SKY);
    stage.Set(FrameBudget::Sky);
    if (CWorldScene::s_unk_ADF570.m_maxViewDepth >= 0.0f) {
        if (CWorldScene::s_exteriorPortalViews.Count()) {
            CWorldScene::CreateInversePortalList();
            CWorldScene::RenderPortalList(&CWorldScene::s_exteriorPortalViews, 1);
        }

        if (CWorldScene::s_portalViews.Count()) {
            CWorldScene::RenderPortalList(&CWorldScene::s_portalViews, 0);
        }

        if (CWorldScene::s_interiorSkybox) {
            DayNight::SetBlendSky(0, CWorldScene::s_interiorSkybox, 0, info->m_interiorFogBlend);
            DayNight::SetBlendSky(1, nullptr, 0, 0.0f);
        }

        if (!s_liquidTypeId) {
            DayNight::RenderSky(&CWorldScene::s_unk_ADF570);
        }
    }

    sky.reset();
    stage.Set(FrameBudget::Liquids);
    {
        SwapProfile::Scope profile(SwapProfile::UNITS);
        FrameBudget::Scope part(FrameBudget::Units);
        CWorldScene::RenderEntitys();
    }
    {
        SwapProfile::Scope profile(SwapProfile::WATER);
        Liquid::UpdateProceduralTextures();
        CWorldScene::PrepareLiquidInstances();

        if ((CWorld::enables & 0x1000000) && CWorldScene::s_liquidRenderer) {
            CWorldScene::s_liquidRenderer->Flush(CWorldScene::s_activeWorldView, 0);
            if (!s_liquidTypeId && !s_viewerMapObjDef) TerrainHorizon::BlendOcean();
        }
    }

    CAaBox weatherBounds;
    weatherBounds.b = C3Vector(0.0f, 0.0f, 0.0f);
    weatherBounds.t = C3Vector(0.0f, 0.0f, 0.0f);

    if (World::s_weather && World::s_weather->GetActiveEffectBounds(&weatherBounds)) {
        weatherBounds.b.x = weatherBounds.b.x + CWorldScene::s_activeWorldView.x;
        weatherBounds.b.y = weatherBounds.b.y + CWorldScene::s_activeWorldView.y;
        weatherBounds.b.z = weatherBounds.b.z + CWorldScene::s_activeWorldView.z;
        weatherBounds.t.x = CWorldScene::s_activeWorldView.x + weatherBounds.t.x;
        weatherBounds.t.y = CWorldScene::s_activeWorldView.y + weatherBounds.t.y;
        weatherBounds.t.z = CWorldScene::s_activeWorldView.z + weatherBounds.t.z;
    }

    GxXformPop(GxXform_World);
    g_theGxDevicePtr->RsPop();
    CursorReleaseItemMips();

    if (CWorld::enables & 0x200000) {
        CWorldScene::RenderCollisionDebug();
        CMap::debugVertexArray.SetCount(0);
        CMap::debugIndexArray.m_count = 0;
    }
}


// VERIFY: 827be241 manual
// OFFSET: 0x007BB670
void CWorldScene::BuildViewMatrices(const C3Vector& position) {
    C44Matrix view;
    CGxMatrixStack& viewStack = g_theGxDevicePtr->m_xforms[GxXform_View];
    view = viewStack.m_mtx[viewStack.m_level];
    C44Matrix projection;
    projection = g_theGxDevicePtr->m_projection;
    C44Matrix viewProjection = view * projection;
    C3Vector normal = TransformDirection(C3Vector(0.0f, 0.0f, 1.0f), view);
    normal.Normalize();
    C3Vector relative = position - CWorldScene::s_activeWorldView;
    C3Vector projected = relative * viewProjection;
    CShadowCache::s_cutoffPlane.x = normal.x;
    CShadowCache::s_cutoffPlane.y = normal.y;
    CShadowCache::s_cutoffPlane.z = normal.z;
    CShadowCache::s_cutoffPlane.w = -(normal.x * projected.x + normal.y * projected.y + normal.z * projected.z);
    CShadowQuery::s_cutoffHeight = position.z + 2.0f;
}
