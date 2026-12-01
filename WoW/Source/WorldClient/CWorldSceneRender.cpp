#include <cfloat>
#include "CWorldSceneRender.h"
#include "WoW/Source/WorldClient/Map.h"
#include "WoW/Source/WorldClient/World.h"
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
#include "Engine/Source/Gx/CGxVertexPC.h"
#include "WoW/Source/ObjectMgrClient/ObjectMgrClient.h"

// Not in the original: horizon water (EsteriaWoW seamless ocean). On maps listed in horizonWaterMaps (sea level z 0)
// every ADT cell within the far clip that the map has no tile for (an empty WDT slot, or outside the 64 x 64 frame) is
// drawn as flat ocean, so the sea never visibly ends at a missing tile or the frame edge. Real tiles keep their own
// sea floor and water; these quads only touch them at tile edges.
static bool OpenOceanOnThisMap() {
    static CVar* s_maps = CVar::Register("horizonWaterMaps", "Map IDs that get flat ocean where they have no terrain "
        "tile (sea level z 0)", 0, "0 1 571 1461 1462", nullptr, CATEGORY_GRAPHICS, false, nullptr, false);

    uint32_t map = ClntObjMgrGetMapID();
    const char* text = s_maps->m_stringValue.m_str;
    char* end;

    for (long id = strtol(text, &end, 10); end != text; text = end, id = strtol(text, &end, 10)) {
        if (static_cast<uint32_t>(id) == map) {
            return true;
        }
    }

    return false;
}

static void RenderOpenOcean() {
    const C3Vector& eye = CWorldScene::s_activeWorldView;

    // Below the surface the quads would hide the sea floor from underneath; real water covers that case.
    if (eye.z < 0.0f || !OpenOceanOnThisMap()) {
        return;
    }

    constexpr float kTile = 1600.0f / 3.0f;
    constexpr float kOrigin = 17066.666f;
    const int32_t reach = static_cast<int32_t>(World::s_farClip / kTile) + 1;
    const int32_t eyeRow = static_cast<int32_t>(floorf((kOrigin - eye.x) / kTile));
    const int32_t eyeCol = static_cast<int32_t>(floorf((kOrigin - eye.y) / kTile));
    const int32_t maxQuads = (2 * reach + 1) * (2 * reach + 1);

    // 16-bit indices: 4 vertices per quad. shortcut: far clips above ~16 km would need a 32-bit index buffer.
    if (maxQuads * 4 > 65535) {
        return;
    }

    DayNight::DNInfo* info = DayNight::GetInfo();
    CImVector color = info->m_bands.m_waterColors[1]; // ocean, deep (Liquid::ExtWaterDepthTexCallback, type 0)
    color.a = 0xFF;

    CGxBuf* vertexBuf = g_theGxDevicePtr->BufStream(GxPoolTarget_Vertex, sizeof(CGxVertexPC), maxQuads * 4);
    CGxBuf* indexBuf = g_theGxDevicePtr->BufStream(GxPoolTarget_Index, 2, maxQuads * 6);
    CGxVertexPC* vertex = reinterpret_cast<CGxVertexPC*>(g_theGxDevicePtr->BufLock(vertexBuf));
    uint16_t* index = reinterpret_cast<uint16_t*>(g_theGxDevicePtr->BufLock(indexBuf));
    int32_t quads = 0;

    for (int32_t row = eyeRow - reach; row <= eyeRow + reach; row++) {
        for (int32_t col = eyeCol - reach; col <= eyeCol + reach; col++) {
            bool inFrame = row >= 0 && row < 64 && col >= 0 && col < 64;

            if (inFrame && (CMap::m_areaInfo[64 * row + col].m_flags & 1)) {
                continue;
            }

            float x0 = kOrigin - row * kTile;
            float y0 = kOrigin - col * kTile;
            uint16_t base = static_cast<uint16_t>(quads * 4);
            vertex[0].p = C3Vector(x0, y0, 0.0f);
            vertex[1].p = C3Vector(x0 - kTile, y0, 0.0f);
            vertex[2].p = C3Vector(x0, y0 - kTile, 0.0f);
            vertex[3].p = C3Vector(x0 - kTile, y0 - kTile, 0.0f);

            // Shaded here, per vertex, the way the HD water looks from afar: the sea reflects more of the sky the
            // flatter it is seen (Schlick Fresnel, water F0 0.02, towards the sky's horizon colour), then fog by
            // distance (the HD shaders fog themselves; fixed-function fog does not reach this draw).
            const DNFogInfo& fog = info->m_fog;
            const CImVector& sky = info->m_bands.m_skyColors[4];

            for (int32_t i = 0; i < 4; i++) {
                float dx = vertex[i].p.x - eye.x;
                float dy = vertex[i].p.y - eye.y;
                float distance = sqrtf(dx * dx + dy * dy + eye.z * eye.z);
                float grazing = 1.0f - eye.z / (distance > 1.0f ? distance : 1.0f);
                float reflect = 0.02f + 0.98f * grazing * grazing * grazing * grazing * grazing;
                float t = fog.m_end > fog.m_start ? (distance - fog.m_start) / (fog.m_end - fog.m_start) : 1.0f;
                t = t < 0.0f ? 0.0f : (t > 1.0f ? 1.0f : t);
                float r = color.r + (sky.r - color.r) * reflect;
                float g = color.g + (sky.g - color.g) * reflect;
                float b = color.b + (sky.b - color.b) * reflect;
                vertex[i].c.r = static_cast<uint8_t>(r + (fog.m_color.r - r) * t);
                vertex[i].c.g = static_cast<uint8_t>(g + (fog.m_color.g - g) * t);
                vertex[i].c.b = static_cast<uint8_t>(b + (fog.m_color.b - b) * t);
                vertex[i].c.a = 0xFF;
            }

            vertex += 4;
            *index++ = base;
            *index++ = static_cast<uint16_t>(base + 1);
            *index++ = static_cast<uint16_t>(base + 2);
            *index++ = static_cast<uint16_t>(base + 2);
            *index++ = static_cast<uint16_t>(base + 1);
            *index++ = static_cast<uint16_t>(base + 3);
            quads++;
        }
    }

    g_theGxDevicePtr->BufUnlock(vertexBuf, 0);
    g_theGxDevicePtr->BufUnlock(indexBuf, 0);
    vertexBuf->m_hasData = 1;
    indexBuf->m_hasData = 1;

    if (!quads) {
        return;
    }

    g_theGxDevicePtr->RsPush();
    C44Matrix world; // camera-relative, like CWorldScene::RenderHorizon
    world.Translate(C3Vector(-eye.x, -eye.y, -eye.z));
    g_theGxDevicePtr->XformPushAndSet(GxXform_World, world);
    GxRsSet(GxRs_Texture0, 0);
    GxRsSet(GxRs_Lighting, 0);
    GxRsSet(GxRs_Culling, 0);
    GxRsSet(GxRs_Fog, 0);
    GxPrimVertexPtr(vertexBuf, GxVBF_PC);
    g_theGxDevicePtr->PrimIndexPtr(indexBuf);

    CGxBatch batch;
    batch.m_primType = GxPrim_Triangles;
    batch.m_start = 0;
    batch.m_count = quads * 6;
    batch.m_minIndex = 0;
    batch.m_maxIndex = quads * 4 - 1;
    g_theGxDevicePtr->Draw(&batch, 1);
    GxXformPop(GxXform_World);
    g_theGxDevicePtr->RsPop();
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
    if (!CWorldScene::s_viewerMapObjDef) {
        CWorldScene::ComputeExteriorSortDistances();
    }

    CWorldScene::UpdateViewerLiquid();
    g_theGxDevicePtr->RsPush();
    g_theGxDevicePtr->XformPush(GxXform_World);

    CWorldScene::s_unused_CD8774 = 0;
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

    CWorldScene::CullMapObjDefGroup();
    CWorldScene::UpdateSortedModels();
    CWorldScene::sortTable.m_pendingExteriorGroupList.UnlinkAll();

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
        scene->m_flags |= 0x1;
        scene->AdvanceTime(static_cast<uint32_t>(CMath::fint_(time * 1000.0f)));
        scene->Animate(cameraPos);
        scene->m_flags &= ~0x1;
    }

    CGUnit_C::UpdateMissileTrajectoryTargeting();
    CShadowQuery::Update();
    CShaderEffect::UpdateProjMatrix();
    CWorldScene::ApplyFogState();
    CWorldScene::RenderChunks();
    RenderOpenOcean();
    CWorldScene::RenderMapObjDefGroups();
    CWorldScene::RenderHorizon();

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

    CWorldScene::RenderEntitys();
    Liquid::UpdateProceduralTextures();
    CWorldScene::PrepareLiquidInstances();

    if ((CWorld::enables & 0x1000000) && CWorldScene::s_liquidRenderer) {
        CWorldScene::s_liquidRenderer->Flush(CWorldScene::s_activeWorldView, 0);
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
