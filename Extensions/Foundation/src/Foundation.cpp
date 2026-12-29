#include "WoW/Source/Object/ObjectClient/ShipArt.h"
// Foundation: a stone skirt under every house that stands on uneven ground, so a home placed on a slope never floats.
//
// A gameobject whose model has a sibling "<model>.foundation" file (World\Esteria\Houses\Retail\<id>.foundation for a
// retail\<id> model; written by Tools/ArcadeProp/build.py or stock_foundations.py: the model's
// ground outline in its own space, a texture and how far up the model the skirt starts) gets a wall hung from that
// outline straight down into the terrain. The wall follows the ground under each point of the outline, a yard apart,
// and is rebuilt whenever the house moves (its world matrix changes) or terrain under it was not streamed in yet.
// A cap over the outline closes it from above. The owner picks the stone: the server sends a style as the house's art
// kit (200 + index, never a GameObjectArtKit row) and "World\Esteria\Houses\Foundation.styles" lists one texture per
// style, in the server's order (mod-esteria-housing SkirtNames); kNoSkirtArtKit hides the skirt and
// any other art kit keeps the outline's own texture. Nothing is sent by the server; the walls and cap join the client's own
// collision (CMap::s_extraFacets), so the local player walks into them as into the house.

#include "Engine/Source/Model2/M2Model.h"
#include "WoW/Source/Object/ObjectClient/Unit_C.h"
#include "Extensions/Housing/src/DeckObjects.h"
#include "Extensions/Foundation/src/ShipSurfaces.h"
#include <cmath>
#include <cstdlib>
#include <cstring>
#include <memory>
#include <string>
#include <unordered_map>
#include <vector>

#include "Engine/Source/BlizzardCore/SFile2-Core.h"
#include "Engine/Source/Gx/CGxDevice/CGxDevice.h"
#include "Engine/Source/Gx/Gx.h"
#include "Engine/Source/Services/Texture.h"
#include "Engine/Source/Tempest/C2Vector.h"
#include "Engine/Source/Tempest/CAaBox.h"
#include "Engine/Source/Tempest/CFacet.h"
#include "Engine/Source/Tempest/C3Vector.h"
#include "Engine/Source/Tempest/C44Matrix.h"
#include "Engine/Source/Tempest/CImVector.h"
#include "Engine/Source/Tempest/CMath.h"
#include "WoW/Source/Extension/ExtensionMgr.h"
#include "WoW/Source/Object/ObjectClient/GameObject_C.h"
#include "WoW/Source/Object/Types.h"
#include "WoW/Source/ObjectMgrClient/ObjectMgrClient.h"
#include "WoW/Source/Ui/WorldFrame.h"
#include "WoW/Source/WorldClient/DayNight__DNInfo.h"
#include "WoW/Source/WorldClient/Map.h"
#include "WoW/Source/WorldClient/MapArea.h"
#include "WoW/Source/WorldClient/World.h"

namespace {

constexpr float kStep = 1.0f;      // yards between ground samples along the outline
constexpr float kBury = 0.6f;      // how far the skirt reaches below the ground, so slopes between samples stay covered
constexpr float kTile = 3.0f;      // yards of wall one repeat of the texture covers
constexpr float kMinDrop = 0.05f;  // ground this close under the house needs no wall

struct Outline {
    std::string texturePath;
    float top = 0.25f;
    std::vector<C2Vector> ring;    // counter-clockwise, model space
    std::vector<uint16_t> cap;     // the ring's triangles (ear clipping), counter-clockwise from above
    CTexture* texture = nullptr;
};

// Ear clipping of a simple counter-clockwise polygon. Collinear corners are skipped, never cut.
std::vector<uint16_t> EarClip(const std::vector<C2Vector>& p) {
    auto cross = [&](int a, int b, int c) {
        return (p[b].x - p[a].x) * (p[c].y - p[a].y) - (p[b].y - p[a].y) * (p[c].x - p[a].x);
    };
    std::vector<int> left(p.size());
    for (size_t i = 0; i < p.size(); ++i)
        left[i] = int(i);
    std::vector<uint16_t> out;
    while (left.size() > 3) {
        bool cut = false;
        const size_t m = left.size();
        for (size_t i = 0; i < m && !cut; ++i) {
            const int a = left[(i + m - 1) % m], b = left[i], c = left[(i + 1) % m];
            if (cross(a, b, c) <= 1e-6f)
                continue;  // reflex or flat
            bool inside = false;
            for (int k : left)
                if (k != a && k != b && k != c && cross(a, b, k) >= 0 && cross(b, c, k) >= 0 && cross(c, a, k) >= 0) {
                    inside = true;
                    break;
                }
            if (inside)
                continue;
            out.insert(out.end(), { uint16_t(a), uint16_t(b), uint16_t(c) });
            left.erase(left.begin() + i);
            cut = true;
        }
        if (!cut)
            break;  // only flat corners left: nothing more to cover
    }
    if (left.size() == 3 && cross(left[0], left[1], left[2]) > 1e-6f)
        out.insert(out.end(), { uint16_t(left[0]), uint16_t(left[1]), uint16_t(left[2]) });
    return out;
}

constexpr uint8_t kStyleArtKit = 200;
constexpr uint8_t kNoSkirtArtKit = 255;  // the owner wants no foundation (mod-esteria-housing NoSkirtArtKit)
constexpr const char* kStylesFile = "World\\Esteria\\Houses\\Foundation.styles";

struct Style {
    std::string path;
    CTexture* texture = nullptr;  // created on first use
};
std::vector<Style> s_styles;
bool s_stylesLoaded;

void LoadStyles() {
    s_stylesLoaded = true;
    void* data = nullptr;
    uint32_t size = 0;
    if (!SFile::LoadFile(kStylesFile, &data, &size, 0, nullptr)) {
        sExtensionMgr->Log("Foundation: no %s, houses keep their own stone", kStylesFile);
        return;
    }
    std::string text(static_cast<const char*>(data), size);
    SFileUnloadFile(data);
    size_t at = 0;
    while (at < text.size()) {
        size_t end = text.find('\n', at);
        std::string line = text.substr(at, end == std::string::npos ? std::string::npos : end - at);
        at = end == std::string::npos ? text.size() : end + 1;
        if (!line.empty() && line.back() == '\r')
            line.pop_back();
        if (!line.empty())
            s_styles.push_back({ line });
    }
    sExtensionMgr->Log("Foundation: %u skirt styles", uint32_t(s_styles.size()));
}

// by model path; a null entry is a model without a foundation file (asked once)
std::unordered_map<std::string, std::unique_ptr<Outline>> s_outlines;

struct Skirt {
    const Outline* outline = nullptr;
    C44Matrix matrix;
    bool built = false;
    bool complete = false;         // every sample had terrain; otherwise retried
    uint32_t retryFrame = 0;
    uint32_t seenFrame = 0;
    std::vector<C3Vector> pos;
    std::vector<C2Vector> uv;
    std::vector<C3Vector> normal;  // one per vertex (flat per segment)
    std::vector<uint16_t> index;
    CAaBox bounds;                 // world space, for the collision query
    uint8_t artKit = 0;            // the house's, read every frame: the owner may change the style
};

CTexture* SkirtTexture(const Skirt& skirt) {
    if (skirt.artKit >= kStyleArtKit && size_t(skirt.artKit - kStyleArtKit) < s_styles.size()) {
        Style& style = s_styles[skirt.artKit - kStyleArtKit];
        if (!style.texture) {
            CStatus status;
            style.texture = TextureCreate(style.path.c_str(), CGxTexFlags(GxTex_LinearMipLinear, 1, 1, 0, 1), &status, 0);
        }
        if (style.texture)
            return style.texture;
    }
    return skirt.outline->texture;
}

std::unordered_map<uint64_t, Skirt> s_skirts;
uint32_t s_frame;

const Outline* LoadOutline(const char* model) {
    std::string key = model;
    auto found = s_outlines.find(key);
    if (found != s_outlines.end())
        return found->second.get();

    std::unique_ptr<Outline> outline;
    std::string file = key.substr(0, key.find_last_of('.')) + ".foundation";
    // the Retail source answers every retail\ name, so a stock house's outline lives in the Esteria tree
    // (Tools/ArcadeProp/stock_foundations.py)
    if (_strnicmp(file.c_str(), "retail\\", 7) == 0)
        file = "World\\Esteria\\Houses\\Retail\\" + file.substr(7);
    void* data = nullptr;
    uint32_t size = 0;
    if (SFile::LoadFile(file.c_str(), &data, &size, 0, nullptr)) {
        outline = std::make_unique<Outline>();
        std::string text(static_cast<const char*>(data), size);
        SFileUnloadFile(data);
        size_t at = 0;
        while (at < text.size()) {
            size_t end = text.find('\n', at);
            std::string line = text.substr(at, end == std::string::npos ? std::string::npos : end - at);
            at = end == std::string::npos ? text.size() : end + 1;
            if (!line.empty() && line.back() == '\r')
                line.pop_back();
            if (line.rfind("texture ", 0) == 0)
                outline->texturePath = line.substr(8);
            else if (line.rfind("top ", 0) == 0)
                outline->top = std::strtof(line.c_str() + 4, nullptr);
            else if (!line.empty()) {
                char* rest = nullptr;
                float x = std::strtof(line.c_str(), &rest);
                float y = std::strtof(rest, nullptr);
                outline->ring.emplace_back(x, y);
            }
        }
        if (outline->ring.size() < 3 || !std::isfinite(outline->top)) {
            sExtensionMgr->Log("Foundation: %s has no usable outline", file.c_str());
            outline.reset();
        } else {
            outline->cap = EarClip(outline->ring);
            CStatus status;
            outline->texture = TextureCreate(outline->texturePath.c_str(),
                CGxTexFlags(GxTex_LinearMipLinear, 1, 1, 0, 1), &status, 0);
            sExtensionMgr->Log("Foundation: %s, %u points, %u cap triangles, texture %s", file.c_str(),
                uint32_t(outline->ring.size()), uint32_t(outline->cap.size() / 3), outline->texture ? "loaded" : "missing");
        }
    }
    const Outline* result = outline.get();
    s_outlines.emplace(std::move(key), std::move(outline));
    return result;
}

enum class Ground { Found, Hole, Unloaded };

// The terrain alone (no models, no water) under a point, as CMap::QueryHeight finds its chunk.
Ground TerrainHeight(float x, float y, float& height) {
    if (CMap::bDungeon)
        return Ground::Hole;
    float chunkY = -(y - 17066.666f) * 0.24f;
    float chunkX = 0.24f * -(x - 17066.666f);
    int32_t cellY = CMath::fint_(chunkY - 0.5f);
    int32_t cellX = CMath::fint_(chunkX - 0.5f);
    if (cellX < 0 || cellY < 0 || cellX >= 64 * 128 || cellY >= 64 * 128)
        return Ground::Hole;
    CMapArea* area = CMap::m_areaTable[64 * ((cellX >> 7) & 0x3F) + ((cellY >> 7) & 0x3F)];
    if (!area || area->m_asyncObject)
        return Ground::Unloaded;
    CMapChunk* chunk = area->m_mapChunks[((cellY >> 3) & 0xF) + 16 * ((cellX >> 3) & 0xF)];
    if (!chunk)
        return Ground::Unloaded;
    C3Vector pos(x, y, 0.0f);
    return CMap::GetHeightTerrain(chunk, pos, cellY, cellX, &height) ? Ground::Found : Ground::Hole;
}

bool SameMatrix(const C44Matrix& a, const C44Matrix& b) {
    return std::memcmp(&a, &b, sizeof(C44Matrix)) == 0;
}

// The wall: for each outline edge, quads a yard wide from the house's underside down into the ground under them.
void Build(Skirt& skirt) {
    skirt.pos.clear();
    skirt.uv.clear();
    skirt.normal.clear();
    skirt.index.clear();
    skirt.complete = true;
    skirt.built = true;

    const auto& ring = skirt.outline->ring;
    const float top = skirt.outline->top;
    float along = 0.0f;
    for (size_t i = 0; i < ring.size(); ++i) {
        const C3Vector a = C3Vector(ring[i].x, ring[i].y, top) * skirt.matrix;
        const C3Vector b = C3Vector(ring[(i + 1) % ring.size()].x, ring[(i + 1) % ring.size()].y, top) * skirt.matrix;
        const float dx = b.x - a.x, dy = b.y - a.y;
        const float length = std::sqrt(dx * dx + dy * dy);
        if (length < 0.01f)
            continue;
        const C3Vector outward(dy / length, -dx / length, 0.0f); // counter-clockwise ring: outside is to the right
        const int steps = std::max(1, int(std::ceil(length / kStep)));

        float lastTop = 0, lastBottom = 0;
        C3Vector last;
        for (int s = 0; s <= steps; ++s) {
            const float t = float(s) / float(steps);
            const C3Vector p(a.x + dx * t, a.y + dy * t, a.z + (b.z - a.z) * t);
            float ground = 0.0f;
            float bottom = p.z;
            switch (TerrainHeight(p.x, p.y, ground)) {
                case Ground::Found:
                    if (ground < p.z - kMinDrop)
                        bottom = ground - kBury;
                    break;
                case Ground::Unloaded:
                    skirt.complete = false;
                    break;
                case Ground::Hole:
                    break; // a cave mouth or a dungeon: no ground to reach
            }
            if (s > 0 && (lastBottom < lastTop || bottom < p.z) && skirt.pos.size() + 4 < 65536) {
                const uint16_t base = uint16_t(skirt.pos.size());
                const float u0 = (along + length * float(s - 1) / float(steps)) / kTile;
                const float u1 = (along + length * t) / kTile;
                skirt.pos.emplace_back(last.x, last.y, lastTop);
                skirt.pos.emplace_back(last.x, last.y, lastBottom);
                skirt.pos.emplace_back(p.x, p.y, p.z);
                skirt.pos.emplace_back(p.x, p.y, bottom);
                skirt.uv.emplace_back(u0, -lastTop / kTile);
                skirt.uv.emplace_back(u0, -lastBottom / kTile);
                skirt.uv.emplace_back(u1, -p.z / kTile);
                skirt.uv.emplace_back(u1, -bottom / kTile);
                for (int k = 0; k < 4; ++k)
                    skirt.normal.push_back(outward);
                for (uint16_t k : { 0, 1, 2, 2, 1, 3 })
                    skirt.index.push_back(uint16_t(base + k));
            }
            last = p;
            lastTop = p.z;
            lastBottom = bottom;
        }
        along += length;
    }

    // the cap: the outline's own triangles at the skirt's top, so nobody looks down into the wall
    if (skirt.pos.size() + ring.size() < 65536) {
        const uint16_t base = uint16_t(skirt.pos.size());
        for (const C2Vector& corner : ring) {
            const C3Vector p = C3Vector(corner.x, corner.y, top) * skirt.matrix;
            skirt.pos.push_back(p);
            skirt.uv.emplace_back(p.x / kTile, p.y / kTile);
            skirt.normal.emplace_back(0.0f, 0.0f, 1.0f);
        }
        for (uint16_t k : skirt.outline->cap)
            skirt.index.push_back(uint16_t(base + k));
    }

    skirt.bounds.b = skirt.bounds.t = skirt.pos.empty() ? C3Vector() : skirt.pos[0];
    for (const C3Vector& p : skirt.pos) {
        skirt.bounds.b.x = std::fmin(skirt.bounds.b.x, p.x); skirt.bounds.t.x = std::fmax(skirt.bounds.t.x, p.x);
        skirt.bounds.b.y = std::fmin(skirt.bounds.b.y, p.y); skirt.bounds.t.y = std::fmax(skirt.bounds.t.y, p.y);
        skirt.bounds.b.z = std::fmin(skirt.bounds.b.z, p.z); skirt.bounds.t.z = std::fmax(skirt.bounds.t.z, p.z);
    }
}

bool Overlap(const CAaBox& a, const CAaBox& b) {
    return a.b.x <= b.t.x && b.b.x <= a.t.x && a.b.y <= b.t.y && b.b.y <= a.t.y && a.b.z <= b.t.z && b.b.z <= a.t.z;
}

// CMap::GetFacets' hook: every skirt triangle (walls and cap) whose bounds touch the query box, as solid as the
// house's own collision. Triangles already face outward (walls) and up (cap), as the plane's winding wants.
void FoundationFacets(const CAaBox& box, World::FacetData* facets) {
    const uint32_t first = facets->facets.Count();
    for (auto& [guid, skirt] : s_skirts) {
        if (!skirt.outline || skirt.index.empty() || !Overlap(box, skirt.bounds))
            continue;
        for (size_t i = 0; i + 2 < skirt.index.size(); i += 3) {
            const C3Vector& v0 = skirt.pos[skirt.index[i]];
            const C3Vector& v1 = skirt.pos[skirt.index[i + 1]];
            const C3Vector& v2 = skirt.pos[skirt.index[i + 2]];
            CAaBox tri;
            tri.b = C3Vector(std::fmin(v0.x, std::fmin(v1.x, v2.x)), std::fmin(v0.y, std::fmin(v1.y, v2.y)),
                std::fmin(v0.z, std::fmin(v1.z, v2.z)));
            tri.t = C3Vector(std::fmax(v0.x, std::fmax(v1.x, v2.x)), std::fmax(v0.y, std::fmax(v1.y, v2.y)),
                std::fmax(v0.z, std::fmax(v1.z, v2.z)));
            if (!Overlap(box, tri) || (tri.t.z - tri.b.z < 0.01f && skirt.normal[skirt.index[i]].z == 0.0f))
                continue;  // outside the query, or a wall quad squashed flat (no drop there)
            CFacet* facet = facets->facets.New();
            facet->plane.From3Pos(v0, v1, v2);
            facet->v[0] = v0;
            facet->v[1] = v1;
            facet->v[2] = v2;
        }
    }
    const uint32_t count = facets->facets.Count();
    if (count > first) {  // ids run beside the facets; 0 = no object, as the flight bounds' facets
        facets->facetIds.SetCount(count);
        std::memset(&facets->facetIds.m_data[first], 0, sizeof(uint64_t) * (count - first));
    }
}

// Reuse the existing visibility pass. A hull can despawn between rendering and movement.
std::vector<WOWGUID> s_hulls;

void ExtraFacets(const CAaBox& box, World::FacetData* facets) {
    FoundationFacets(box, facets);
    for (WOWGUID guid : s_hulls) {
        if (guid == CGUnit_C::s_activeMover || guid == CMap::s_facetMover)
            continue; // never collide with the hull being steered, here or by another player
        auto* ship = static_cast<CGUnit_C*>(ClntObjMgrObjectPtr(guid, TYPEMASK_UNIT, __FILE__, __LINE__));
        if (!ship || !ship->GetObjectModel() || !ship->GetObjectModel()->IsLoaded())
            continue;
        C44Matrix world = ship->GetMatrix(); // transport space is already in yards
        const float radius = 95.0f;
        if (world.d0 + radius < box.b.x || world.d0 - radius > box.t.x ||
            world.d1 + radius < box.b.y || world.d1 - radius > box.t.y ||
            world.d2 + radius < box.b.z || world.d2 - radius > box.t.z)
            continue;
        uint32_t first = facets->facets.Count();
        auto mesh = ShipSurface(ship->m_obj->m_entryID);
        if (mesh.native) {
            C44Matrix art = ShipArt(ship->m_obj->m_entryID);
            art.Scale(ship->GetTrueScale());
            world = art * world;
            ship->GetObjectModel()->GetCollisionFacets(box, world, facets->facets);
        } else {
            for (size_t i = 0; i < mesh.count; ++i) {
                C3Vector v[3];
                for (int j = 0; j < 3; ++j) {
                    const short* p = mesh.faces[i] + 3 * j;
                    v[j] = C3Vector(p[0] * .01f, p[1] * .01f, p[2] * .01f) * world;
                }
                CAaBox bounds;
                bounds.b = bounds.t = v[0];
                for (int j = 1; j < 3; ++j) {
                    bounds.b.x = std::fmin(bounds.b.x, v[j].x);
                    bounds.b.y = std::fmin(bounds.b.y, v[j].y);
                    bounds.b.z = std::fmin(bounds.b.z, v[j].z);
                    bounds.t.x = std::fmax(bounds.t.x, v[j].x);
                    bounds.t.y = std::fmax(bounds.t.y, v[j].y);
                    bounds.t.z = std::fmax(bounds.t.z, v[j].z);
                }
                if (!Overlap(box, bounds))
                    continue;
                CFacet* f = facets->facets.New();
                f->plane.From3Pos(v[0], v[1], v[2]);
                for (int j = 0; j < 3; ++j)
                    f->v[j] = v[j];
            }
        }
        if (DeckObjects::facets)
            DeckObjects::facets(guid.m_guid, box, facets);
        facets->facetIds.SetCount(facets->facets.Count());
        for (uint32_t i = first; i < facets->facets.Count(); ++i)
            facets->facetIds.m_data[i] = guid.m_guid;
    }
}

// Finds the houses in view and keeps their skirts current; forgets the ones that left.
void Update() {
    ++s_frame;
    s_hulls.clear();
    if (!s_stylesLoaded)
        LoadStyles();
    ObjectMgr* mgr = ClntObjMgrGetCurrent();
    if (!mgr || ClntObjMgrGetActivePlayer() == WOWGUID())
        return s_skirts.clear();

    for (CGObject_C* object = mgr->m_visibleObjects.Head(); object; object = mgr->m_visibleObjects.Next(object)) {
        if ((object->m_obj->m_type & TYPEMASK_UNIT) &&
            ShipIndex(object->m_obj->m_entryID) >= 0)
            s_hulls.push_back(object->m_obj->m_guid);
        if (!(object->m_obj->m_type & TYPEMASK_GAMEOBJECT))
            continue;
        auto* go = static_cast<CGGameObject_C*>(object);
        const uint64_t guid = object->m_obj->m_guid.m_guid;
        auto it = s_skirts.find(guid);
        if (it == s_skirts.end()) {
            const char* model = go->GetModelFileNameInternal();
            const Outline* outline = model ? LoadOutline(model) : nullptr;
            it = s_skirts.emplace(guid, Skirt()).first;
            it->second.outline = outline;
        }
        Skirt& skirt = it->second;
        skirt.seenFrame = s_frame;
        if (!skirt.outline)
            continue;
        skirt.artKit = uint8_t(go->m_gameObject->m_artKit);
        if (skirt.artKit == kNoSkirtArtKit) {
            skirt.index.clear();  // neither drawn nor solid
            skirt.built = false;
            continue;
        }
        // built as CGGameObject_C::UpdateWorldObject builds m_matrix: a WMO gameobject never runs that, its m_matrix stays zero
        C44Matrix matrix;
        matrix.Identity();
        matrix.Translate(go->GetPosition());
        matrix.Rotate(go->GetRotation());
        matrix.Scale(go->GetScale());
        const bool moved = !skirt.built || !SameMatrix(matrix, skirt.matrix);
        if (moved || (!skirt.complete && s_frame >= skirt.retryFrame)) {
            skirt.matrix = matrix;
            Build(skirt);
            skirt.retryFrame = s_frame + 30;
        }
    }
    for (auto it = s_skirts.begin(); it != s_skirts.end();)
        it = it->second.seenFrame == s_frame ? std::next(it) : s_skirts.erase(it);
}

uint8_t Channel(float v) {
    return uint8_t(std::lround(std::fmin(1.0f, std::fmax(0.0f, v)) * 255.0f));
}

class FoundationRender : public RenderScript {
    public:
    FoundationRender() : RenderScript("Foundation") {}

    // Drawn where the loot beam draws (WoW/Source/Ui/LootBeam.cpp): the world's target and depth are bound, so the
    // house and the hillside in front of a skirt hide it; it writes depth so what draws later sees it as solid.
    void OnWorldComposite() override {
        if (!g_theGxDevicePtr || !g_theGxDevicePtr->m_context || !World::s_m2Scene || !CGWorldFrame::GetActiveCamera())
            return;
        Update();

        // the scene's light, so a skirt darkens with the evening as the house above it does; fog folded into the
        // colour by distance (fixed-function fog is not set up at this point of the frame)
        const DNLightState& light = DayNight::g_dnInfo.m_light0;
        const DNFogInfo& fog = DayNight::g_dnInfo.m_fog;
        const C3Vector eye = CWorldScene::s_activeWorldView;
        auto* device = g_theGxDevicePtr;
        bool begun = false;
        std::vector<CImVector> colors;

        for (auto& [guid, skirt] : s_skirts) {
            if (!skirt.outline || skirt.index.empty())
                continue;
            CTexture* source = SkirtTexture(skirt);
            CGxTex* texture = source ? TextureGetGxTex(source, 0, nullptr) : nullptr;
            if (!texture)
                continue;
            if (!begun) {
                begun = true;
                device->RsPush();
                C44Matrix world, identity;
                world.Translate(C3Vector(-eye.x, -eye.y, -eye.z));
                device->XformPushAndSet(GxXform_World, world);
                device->XformPushAndSet(GxXform_Tex0, identity);
                device->RsSet(GxRs_VertexShader, static_cast<void*>(nullptr));
                device->RsSet(GxRs_PixelShader, static_cast<void*>(nullptr));
                device->RsSet(GxRs_Texture1, static_cast<void*>(nullptr));
                GxRsSet(GxRs_ColorOp0, 0);         // texture times vertex colour
                GxRsSet(GxRs_AlphaOp0, 0);
                GxRsSet(GxRs_ColorOp1, 3);         // stage 1 passes stage 0 through
                GxRsSet(GxRs_TexGen0, 0);
                GxRsSet(GxRs_TextureCoord0, 0);
                GxRsSet(GxRs_TextureShader0, 0);
                GxRsSet(GxRs_PolygonOffset, 0.0f);
                GxRsSet(GxRs_MatDiffuse, -1);
                GxRsSet(GxRs_Culling, 0);
                GxRsSet(GxRs_Fog, 0);
                GxRsSet(GxRs_Lighting, 0);
                GxRsSet(GxRs_ColorWrite, 15);
                GxRsSet(GxRs_ScissorTest, 0);
                GxRsSet(GxRs_DepthTest, 1);
                GxRsSet(GxRs_DepthFunc, 0);        // less or equal
                GxRsSet(GxRs_DepthWrite, 1);
                GxRsSet(GxRs_BlendingMode, 0);     // opaque
                GxUpdateAlphaRef(GxRs_AlphaRef);
            }

            colors.resize(skirt.pos.size());
            for (size_t i = 0; i < skirt.pos.size(); ++i) {
                const C3Vector& n = skirt.normal[i];
                const float lit = std::fmax(0.0f, -(n.x * light.m_dir.x + n.y * light.m_dir.y + n.z * light.m_dir.z));
                float c[3] = {
                    light.m_ambient.r / 255.0f + light.m_diffuse.r / 255.0f * lit,
                    light.m_ambient.g / 255.0f + light.m_diffuse.g / 255.0f * lit,
                    light.m_ambient.b / 255.0f + light.m_diffuse.b / 255.0f * lit,
                };
                const C3Vector d(skirt.pos[i].x - eye.x, skirt.pos[i].y - eye.y, skirt.pos[i].z - eye.z);
                const float distance = std::sqrt(d.x * d.x + d.y * d.y + d.z * d.z);
                const float f = fog.m_end > fog.m_start
                    ? std::fmin(1.0f, std::fmax(0.0f, (distance - fog.m_start) / (fog.m_end - fog.m_start))) : 0.0f;
                c[0] += (fog.m_color.r / 255.0f - c[0]) * f;
                c[1] += (fog.m_color.g / 255.0f - c[1]) * f;
                c[2] += (fog.m_color.b / 255.0f - c[2]) * f;
                colors[i] = CImVector(Channel(c[2]), Channel(c[1]), Channel(c[0]), 255);
            }

            device->RsSet(GxRs_Texture0, texture);
            GxPrimLockVertexPtrs(uint32_t(skirt.pos.size()), skirt.pos.data(), sizeof(C3Vector), skirt.normal.data(),
                sizeof(C3Vector), colors.data(), sizeof(CImVector), nullptr, 0, skirt.uv.data(), sizeof(C2Vector), nullptr, 0);
            GxDrawLockedElements(GxPrim_Triangles, uint32_t(skirt.index.size()), skirt.index.data());
            GxPrimUnlockVertexPtrs();
        }

        if (begun) {
            GxXformPop(GxXform_Tex0);
            GxXformPop(GxXform_World);
            device->RsPop();
        }
    }
};

}

void AddFoundationExtension() {
    new FoundationRender();
    CMap::s_extraFacets = ExtraFacets;
    g_overDeck = OverDeck;
}
