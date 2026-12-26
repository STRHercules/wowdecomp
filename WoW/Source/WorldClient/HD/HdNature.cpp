// Not in the original binary. See HdNature.h; how they move and look is NatureLife.h.
#include "WoW/Source/WorldClient/HD/HdNature.h"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <string>
#include <unordered_map>
#include <vector>

#include "Engine/Source/BLPFile/blp.h"
#include "Engine/Source/ConsoleBase/ConsoleVar.h"
#include "Engine/Source/Gx/GxEffects.h"
#include "Engine/Source/Model2/M2Data.h"
#include "Engine/Source/Model2/M2Light.h"
#include "Engine/Source/Model2/M2Model.h"
#include "Engine/Source/Model2/M2Shared.h"
#include "WoW/Source/DB/Rec/GroundEffectDoodadRec.h"
#include "WoW/Source/Ui/OptionCVars.h"
#include "WoW/Source/WorldClient/CDetailDoodadData.h"
#include "WoW/Source/WorldClient/DayNight.h"
#include "WoW/Source/WorldClient/DayNight__DNInfo.h"
#include "WoW/Source/WorldClient/DetailDoodad.h"
#include "WoW/Source/WorldClient/HD/BirdLife.h"
#include "WoW/Source/WorldClient/HD/HdCamera.h"
#include "WoW/Source/WorldClient/HD/HdDetailDoodad.h"
#include "WoW/Source/WorldClient/HD/HdGrassWind.h"
#include "WoW/Source/WorldClient/HD/HdLand.h"
#include "WoW/Source/WorldClient/HD/HdMeadow.h"
#include "WoW/Source/WorldClient/HD/NatureLife.h"
#include "WoW/Source/WorldClient/LivingWind.h"
#include "WoW/Source/WorldClient/Map.h"
#include "WoW/Source/WorldClient/MapChunk.h"
#include "WoW/Source/WorldClient/MapDoodadDef.h"
#include "WoW/Source/WorldClient/MapLight.h"
#include "WoW/Source/WorldClient/MapWeather.h"
#include "WoW/Source/WorldClient/StormFronts.h"
#include "WoW/Source/WorldClient/Types.h"
#include "WoW/Source/WorldClient/World.h"

namespace {
#include "WoW/Source/WorldClient/HD/Shaders/NatureSpirv.inc"

    using namespace NatureLife;
    using HD::Meadow::kCell;

    constexpr uint32_t kMaxDrawn = 2048;            // quads on screen at once; past it the farthest are left out
    constexpr float kBlossomReach = 60.0f;
    constexpr float kChunk = 100.0f / 3.0f;
    constexpr float kUsualPlants = 700.0f;          // of a chunk; one baked denser or thinner has about as many blossoms
    constexpr double kTreeSeconds = 1.0;            // how often the trees around are looked up
    constexpr size_t kMaxTrees = 48;
    static_assert(kButterflyReach + 2 * kCell < HD::Meadow::kReach && kDragonflyReach + 4 * kCell < HD::Meadow::kReach && kTreeReach < HD::Meadow::kReach);

    struct State {
        GxEffects::Device* device = nullptr;
        const GxEffects::Program* vertex = nullptr;
        const GxEffects::Program* fragment = nullptr;
        GxEffects::Texture* table = nullptr;
        GxEffects::Texture* depth = nullptr;
        uint32_t width = 0;
        uint32_t height = 0;
        bool failed = false;
    };

    // Where the top of a ground plant's model is; height 0: carries no blossom.
    struct Tuft { float x = 0.0f, y = 0.0f, height = 0.0f; };

    State s_state;
    std::vector<Sprite> s_drawn;
    std::vector<Tree> s_trees;
    double s_treesAt = -1.0e9;
    int32_t s_treesMap = -1;
    double s_last = 0.0;
    double s_drift[2] = {};
    CVar* s_flowers = nullptr;
    CVar* s_butterflies = nullptr;
    CVar* s_dragonflies = nullptr;
    CVar* s_pollen = nullptr;
    CVar* s_leaves = nullptr;
    CVar* s_birds = nullptr;
    CVar* s_density = nullptr;
    CVar* s_glow = nullptr;
    CVar* s_info = nullptr;
    char s_lastInfo[128] = {};

    void Info(const char* value) {
        if (s_info && std::strcmp(s_lastInfo, value)) {
            std::snprintf(s_lastInfo, sizeof s_lastInfo, "%s", value);
            s_info->Set(s_lastInfo, true, false, false, false);
        }
    }

    bool Ready(GxEffects::Device* device, uint32_t width, uint32_t height) {
        State& st = s_state;
        if (device != st.device) {
            // A new device: what the old one made is gone with it.
            st = State();
            st.device = device;
        }
        if (st.failed) return false;
        if (!st.vertex) {
            st.vertex = device->CreateProgram(kNatureVert, sizeof kNatureVert, "Nature vertex");
            st.fragment = device->CreateProgram(kNatureFrag, sizeof kNatureFrag, "Nature");
            st.table = device->CreateTexture(kMaxDrawn, kSpriteRows, GxEffects::Format::RGBA32F, false);
            if (!st.vertex || !st.fragment || !st.table) {
                st.failed = true;
                return false;
            }
        }
        if (st.width != width || st.height != height) {
            device->Destroy(st.depth);
            st.depth = device->CreateTexture(width, height, GxEffects::Format::Depth, false);
            st.width = width;
            st.height = height;
        }
        return st.depth != nullptr;
    }

    V3 From(const C3Vector& v) { return { v.x, v.y, v.z }; }

    // How much of something at `at` the haze leaves: they are drawn over either pack's fog.
    float Clear(V3 at, float reach) {
        const DNFogInfo& fog = DayNight::g_dnInfo.m_fog;
        const float distance = std::sqrt(Dot(at, at));
        const float seen = fog.m_end > fog.m_start ? std::clamp((fog.m_end - distance) / (fog.m_end - fog.m_start), 0.0f, 1.0f) : 1.0f;
        return seen * std::exp(-distance / 300.0f) * (1.0f - Smooth(reach * 0.75f, reach, distance));
    }

    const Tuft& TuftOf(uint32_t id) {
        static std::unordered_map<uint32_t, Tuft> s_tufts;
        auto known = s_tufts.find(id);
        if (known != s_tufts.end()) return known->second;
        Tuft tuft;
        const CDetailDoodadData* data = CDetailDoodad::s_doodadList[id];
        const CM2Shared* shared = data && data->m_model ? data->m_model->m_shared : nullptr;
        if (shared && shared->m_data && shared->m_skinData && data->m_record && HD::Meadow::Plant(data->m_record->m_doodadpath) && !std::strstr(data->m_record->m_doodadpath, "ush")) {
            const auto& used = shared->m_skinData->m_vertices;
            float top = 0.0f, x = 0.0f, y = 0.0f, count = 0.0f;
            for (uint32_t n = 0; n < used.m_count; ++n) top = std::max(top, shared->m_data->m_vertices[used[n]].m_position.z);
            for (uint32_t n = 0; n < used.m_count; ++n) {
                const auto& at = shared->m_data->m_vertices[used[n]].m_position;
                if (at.z < top * 0.85f) continue;
                x += at.x;
                y += at.y;
                count += 1.0f;
            }
            // Not flat clover, nor what is taller than a flower.
            if (count > 0.0f && top > 0.2f && top < 2.5f) tuft = { x / count, y / count, top };
        }
        return s_tufts.emplace(id, tuft).first->second;
    }

    // The grass drawn this frame, a blossom on the tip of some of it. Its plants and their sway are the client's own.
    void Blossoms(const Scene& scene, V3 eye, double now, float density, float night) {
        const float reach = std::min(kBlossomReach, CWorld::detailDoodadDist * 0.85f);      // where the grass starts to fade
        const bool sways = HD::DetailDoodadOurs();
        for (CDetailDoodadInst* inst = CMap::s_detailDoodadUpdateList.Head(); inst; inst = CMap::s_detailDoodadUpdateList.Next(inst)) {
            const CMapChunk* chunk = inst->m_chunk;
            if (!chunk || inst->m_age) continue;    // not drawn this frame
            const V3 corner = From(chunk->m_topLeftCoords) - eye;
            const V3 middle = From(chunk->m_sphere.c) - eye;
            if (Dot(middle, middle) > (reach + kChunk) * (reach + kChunk)) continue;
            uint32_t plants = 0;
            for (CDetailDoodadInstBatch& batch : inst->m_batches) plants += batch.m_adds.Count();
            const float share = density * std::min(2.0f, kUsualPlants / std::max(plants, 1u));
            for (CDetailDoodadInstBatch& batch : inst->m_batches) {
                if (!batch.m_texture) continue;
                for (uint32_t n = 0; n < batch.m_adds.Count(); ++n) {
                    const CDetailDoodadInstAdd& add = batch.m_adds[n];
                    const int32_t i = chunk->m_cOffset.x * 4096 + static_cast<int32_t>(add.m_position.x * 100.0f), j = chunk->m_cOffset.y * 4096 + static_cast<int32_t>(add.m_position.y * 100.0f);
                    const float chance = Unit(i, j, 701);
                    if (chance >= kMostBlossoms * share) continue;      // more than any place has
                    const float x = chunk->m_topLeftCoords.x + add.m_position.x, y = chunk->m_topLeftCoords.y + add.m_position.y;
                    if (chance >= BlossomShare(x, y) * share) continue;
                    const V3 foot = corner + From(add.m_position);
                    const float opacity = Clear(foot, reach);
                    if (opacity <= 0.004f) continue;
                    const Tuft& tuft = TuftOf(add.m_doodadId);
                    if (tuft.height <= 0.0f) continue;
                    const float c = std::cos(add.m_rotation), s = std::sin(add.m_rotation), high = tuft.height * add.m_scale * 0.92f;
                    const bool leans = (CDetailDoodad::s_doodadList[add.m_doodadId]->m_record->m_flags & 1) != 0;
                    V3 tip = leans ? From(add.m_normal) * high : V3{ 0.0f, 0.0f, high };
                    tip = tip + V3{ tuft.x * c - tuft.y * s, tuft.y * c + tuft.x * s, 0.0f } * add.m_scale;
                    if (sways) {
                        const float offset[3] = { corner.x, corner.y, corner.z };
                        const float place[3] = { add.m_position.x + tip.x, add.m_position.y + tip.y, add.m_position.z + tip.z };
                        float sway[2];
                        HD::GrassWindSway(offset, place, scene.View(foot).z, batch.m_windClass, sway);
                        tip = tip + V3{ sway[0], sway[1], 0.0f };
                    }
                    PutBlossom(s_drawn, scene, foot, foot + tip, SpeciesAt(x, y, Unit(i, j, 702)), Unit(i, j, 703), add.m_color.a ? 1.0f : 0.35f, night, now, opacity);
                }
            }
        }
    }

    // Butterflies over the plants, dragonflies over ponds with plants on the bank.
    void Fliers(const Scene& scene, V3 eye, double now, float density, float active, bool butterflies, bool dragonflies) {
        const int32_t ei = static_cast<int32_t>(std::floor(eye.x / kCell)), ej = static_cast<int32_t>(std::floor(eye.y / kCell));
        const int32_t cells = static_cast<int32_t>(std::max(kButterflyReach, kDragonflyReach) / kCell) + 1;
        const auto bank = [&](int32_t i, int32_t j) {
            for (int32_t di = -2; di <= 2; ++di)
                for (int32_t dj = -2; dj <= 2; ++dj) {
                    const HD::Meadow::Cell* cell = HD::Meadow::At(i + di, j + dj, now);
                    if (cell && cell->home) return true;
                }
            return false;
        };
        for (int32_t i = ei - cells; i <= ei + cells; ++i) {
            for (int32_t j = ej - cells; j <= ej + cells; ++j) {
                const HD::Meadow::Cell* cell = HD::Meadow::At(i, j, now);
                if (!cell) continue;
                if (butterflies && cell->home && !cell->pond && ButterflyLives(i, j, density)) {
                    const V3 at = ButterflyAt(i, j, now), next = ButterflyAt(i, j, now + 0.08);
                    const HD::Meadow::Cell* under = HD::Meadow::At(static_cast<int32_t>(std::floor(at.x / kCell)), static_cast<int32_t>(std::floor(at.y / kCell)), now);
                    // Over a wall's foot or a bank the ground of its own cell would leave it in the air: the higher one.
                    const float own = cell->GroundAt(at.x, at.y), ground = under && under->ground ? std::max(own, under->GroundAt(at.x, at.y)) : own;
                    const V3 seen = V3{ at.x, at.y, ground + at.z } - eye;
                    PutButterfly(s_drawn, scene, seen, next - at, ButterflyBeat(i, j, now), Unit(i, j, 302), active * Clear(seen, kButterflyReach));
                }
                if (dragonflies && cell->pond && DragonflyLives(i, j, density) && bank(i, j)) {
                    const Darting fly = DragonflyAt(i, j, now);
                    const V3 seen = V3{ fly.at.x, fly.at.y, cell->water + fly.at.z } - eye;
                    PutDragonfly(s_drawn, scene, seen, fly.heading, Unit(i, j, 405), active * Clear(seen, kDragonflyReach));
                }
            }
        }
    }

    void Pollen(const Scene& scene, V3 eye, double now, float density, float active) {
        const int32_t count = static_cast<int32_t>(kPollen * density);
        for (int32_t n = 0; n < count; ++n) {
            Speck speck = PollenAt(n, now, s_drift[0], s_drift[1], eye.x, eye.y);
            if (speck.opacity <= 0.0f) continue;
            // Between the four cells around it: over the meadow it shows, off it it fades.
            const float x = (eye.x + speck.at.x) / kCell - 0.5f, y = (eye.y + speck.at.y) / kCell - 0.5f;
            const int32_t i = static_cast<int32_t>(std::floor(x)), j = static_cast<int32_t>(std::floor(y));
            float green = 0.0f, ground = 0.0f, known = 0.0f;
            for (int32_t corner = 0; corner < 4; ++corner) {
                const int32_t ci = i + (corner & 1), cj = j + (corner >> 1);
                const float weight = (1.0f - std::fabs(x - ci)) * (1.0f - std::fabs(y - cj));
                const HD::Meadow::Cell* cell = HD::Meadow::At(ci, cj, now);
                if (!cell || !cell->ground) continue;
                known += weight;
                ground += weight * cell->z;
                if (cell->home) green += weight;
            }
            if (green <= 0.0f || known <= 0.0f) continue;
            speck.at.z += ground / known - eye.z;
            PutSpeck(s_drawn, scene, speck.at, speck.seed, Unit(n, 7, 520), now, speck.opacity * green * active * Clear(speck.at, kPollenBox * 0.6f));
        }
    }

    // The colours of a tree's leaves, from the texture its model names that has the most of them cut out; each model is
    // read once, one a call, as the file comes off the disk. Null: it has none, or its turn has not come.
    const V3* LeavesOf(const CM2Shared* shared, bool& busy) {
        struct Known { bool sheds = false; V3 colours[2]; };
        static std::unordered_map<std::string, Known> s_known;
        auto known = s_known.find(shared->m_fileName);
        if (known == s_known.end()) {
            const bool sheds = Sheds(shared->m_fileName);
            if (sheds && (busy || !shared->m_data)) return nullptr;
            Known tree;
            if (sheds) {
                busy = true;
                float most = 0.0f;
                for (uint32_t n = 0; n < std::min(shared->m_data->m_textures.m_count, 12u); ++n) {
                    const M2Texture& texture = shared->m_data->m_textures[n];
                    CBLPFile image;
                    if (texture.m_type || texture.m_filename.m_count < 2 || !image.Open(texture.m_filename.Data(), 1)) continue;
                    uint32_t level = 0;
                    while (std::max(image.Width(level), image.Height(level)) > 128 && image.IsValidMip(level + 1)) ++level;
                    uint8_t* texels = nullptr;
                    uint32_t stride = 0;
                    if (image.Lock(PIXEL_ARGB8888, level, texels, stride)) {
                        V3 colours[2];
                        const float share = texels ? LeafTint(texels, image.Width(level) * image.Height(level), colours) : 0.0f;
                        if (share > most) {
                            most = share;
                            tree.sheds = true;
                            std::copy(colours, colours + 2, tree.colours);
                        }
                        image.Unlock(level);
                    }
                    image.Close();
                }
            }
            known = s_known.emplace(shared->m_fileName, tree).first;
        }
        return known->second.sheds ? known->second.colours : nullptr;
    }

    // The trees with leaves to lose around the camera, from the doodads placed in the chunks there.
    void FindTrees(V3 eye) {
        s_trees.clear();
        const int32_t around = static_cast<int32_t>(kTreeReach / kChunk) + 1;
        std::vector<const CMapDoodadDef*> seen;
        bool busy = false;
        for (int32_t a = -around; a <= around; ++a) {
            for (int32_t b = -around; b <= around; ++b) {
                C3Vector at(eye.x + a * kChunk, eye.y + b * kChunk, 0.0f);
                CMapChunk* chunk = nullptr;
                float z = 0.0f;
                CMap::LinkStaticEntityGetChunk(at, &z, &chunk);
                if (!chunk) continue;
                for (CMapBaseObjLink* link = chunk->m_doodadDefLinkList.Head(); link; link = chunk->m_doodadDefLinkList.Next(link)) {
                    const CMapDoodadDef* doodad = static_cast<const CMapDoodadDef*>(link->m_owner);
                    if (!doodad || !(doodad->m_flags & MAPOBJ_FLAG_PREPARED) || !doodad->m_model || !doodad->m_model->m_shared) continue;
                    const CAaBox& box = doodad->m_bbox;
                    const V3 away = V3{ (box.b.x + box.t.x) * 0.5f, (box.b.y + box.t.y) * 0.5f, eye.z } - eye;
                    const float height = box.t.z - doodad->m_position.z;
                    if (Dot(away, away) > kTreeReach * kTreeReach || height < 4.0f) continue;
                    Tree tree;
                    const V3* colours = LeavesOf(doodad->m_model->m_shared, busy);
                    if (!colours) continue;
                    std::copy(colours, colours + 2, tree.colours);
                    if (std::find(seen.begin(), seen.end(), doodad) != seen.end()) continue;     // it stands in several chunks
                    seen.push_back(doodad);
                    tree.base = { away.x + eye.x, away.y + eye.y, doodad->m_position.z };
                    tree.radius = std::min(0.40f * std::min(box.t.x - box.b.x, box.t.y - box.b.y), 28.0f);
                    tree.low = std::min(0.35f * height, 14.0f);
                    tree.high = std::min(0.75f * height, 24.0f);
                    tree.own = static_cast<int32_t>(tree.base.x * 8.0f) * 4099 + static_cast<int32_t>(tree.base.y * 8.0f);
                    s_trees.push_back(tree);
                }
            }
        }
        if (s_trees.size() > kMaxTrees) {
            const auto away = [&](const Tree& tree) { return (tree.base.x - eye.x) * (tree.base.x - eye.x) + (tree.base.y - eye.y) * (tree.base.y - eye.y); };
            std::nth_element(s_trees.begin(), s_trees.begin() + kMaxTrees, s_trees.end(), [&](const Tree& a, const Tree& b) { return away(a) < away(b); });
            s_trees.resize(kMaxTrees);
        }
    }

    void Leaves(const Scene& scene, V3 eye, double now, float density, V3 wind, float strength) {
        if (s_treesMap != s_mapId || now - s_treesAt > kTreeSeconds) {
            s_treesMap = s_mapId;
            s_treesAt = now;
            FindTrees(eye);
        }
        const float here[3] = { eye.x, eye.y, eye.z };
        const bool inside = LivingWind::RoofOpenness(here) == 0.0f;
        for (const Tree& tree : s_trees) {
            const float offX = tree.base.x - eye.x, offY = tree.base.y - eye.y, within = kLeafReach + tree.radius + 20.0f * std::sqrt(Dot(wind, wind));
            if (offX * offX + offY * offY > within * within) continue;
            const float busy = 0.50f + 0.35f * strength + 0.35f * LivingWind::GustAt(tree.base.x, tree.base.y);
            const int32_t slots = static_cast<int32_t>(LeavesOn(tree) * density);
            for (int32_t slot = 0; slot < slots; ++slot) {
                Falling leaf = LeafAt(tree, slot, now, wind.x, wind.y, busy);
                const float awayX = leaf.at.x - eye.x, awayY = leaf.at.y - eye.y;
                if (leaf.opacity <= 0.0f || awayX * awayX + awayY * awayY > kLeafReach * kLeafReach) continue;
                const HD::Meadow::Cell* cell = HD::Meadow::At(static_cast<int32_t>(std::floor(leaf.at.x / kCell)), static_cast<int32_t>(std::floor(leaf.at.y / kCell)), now);
                const float ground = (cell && cell->ground ? std::max(cell->GroundAt(leaf.at.x, leaf.at.y), cell->water) : tree.base.z) + 0.03f;
                const float landed = (ground - tree.base.z - leaf.at.z) / leaf.speed;
                if (landed > 0.0f) {
                    leaf = LeafAt(tree, slot, now, wind.x, wind.y, busy, landed);
                    leaf.opacity *= 1.0f - Smooth(static_cast<float>(kLeafRest) - 1.5f, static_cast<float>(kLeafRest), landed);
                    leaf.at.z = ground - tree.base.z;
                }
                const V3 at = { leaf.at.x, leaf.at.y, tree.base.z + leaf.at.z };
                const float place[3] = { at.x, at.y, at.z };
                if (inside && LivingWind::RoofOpenness(place) != 1.0f) continue;     // not through the roof
                PutLeaf(s_drawn, scene, at - eye, leaf, tree, Smooth(-0.2f, 0.1f, landed), Clear(at - eye, kLeafReach));
            }
        }
    }

    BirdLife::Land LandOf(uint32_t zone, float air, float humidity) {
        // Duskwood, Deadwind Pass, the Plaguelands, Tirisfal, Silverpine, Felwood, Ghostlands, Icecrown and the burnt lands.
        for (uint32_t dark : { 10u, 41u, 28u, 139u, 85u, 130u, 361u, 3433u, 210u, 4u, 46u, 51u }) if (zone == dark) return BirdLife::Dark;
        return air < 2.0f ? BirdLife::Cold : humidity < 0.26f ? BirdLife::Desert : BirdLife::Mild;
    }

    // The flocks in the sky. Each keeps to the lie of the land under it, eased, as a cliff does not lift it at once.
    uint32_t Birds(const Scene& scene, V3 eye, float density, float awake, float elapsed) {
        struct Height { float z; double seen; };
        static std::unordered_map<int64_t, Height> s_heights;
        static std::vector<BirdLife::Flock> s_flocks;
        static BirdLife::Land s_land = BirdLife::Mild;
        static int32_t s_landMap = -1;
        static float s_there = 0.0f;
        static double s_asked = -1.0e9;
        static BirdLife::Land s_wanted = BirdLife::Mild;
        const double clock = StormFronts::Clock();
        if (std::fabs(clock - s_asked) > 1.0) {
            float air = 0.0f, humidity = 0.0f;
            uint32_t zone = 0;
            if (LivingWind::Climate(air, humidity, zone)) {
                const float own = Storms::ZoneHumidity(zone);
                s_wanted = LandOf(zone, air, own >= 0.0f ? own : humidity);
            }
            s_asked = clock;
        }
        if (s_landMap != s_mapId) {
            s_landMap = s_mapId;
            s_heights.clear();
            s_there = 0.0f;
        }
        // Over a border with other birds these go before those come.
        s_there = std::clamp(s_there + (s_land == s_wanted ? 0.5f : -0.5f) * elapsed, 0.0f, 1.0f);
        if (s_there <= 0.0f) s_land = s_wanted;
        HD::Land::Update();
        BirdLife::Collect(s_mapId, s_land, clock, eye.x, eye.y, density, HD::Land::Water, s_flocks);
        uint32_t seen = 0;
        for (const BirdLife::Flock& flock : s_flocks) {
            float ground = 0.0f;
            const bool known = HD::Land::Smoothed(static_cast<float>(flock.x), static_cast<float>(flock.y), ground);
            auto height = s_heights.find(flock.key);
            if (height == s_heights.end()) {
                if (!known) continue;
                height = s_heights.emplace(flock.key, Height{ ground, clock }).first;
            }
            if (known) height->second.z += (ground - height->second.z) * std::min(elapsed / 3.0f, 1.0f);
            height->second.seen = clock;
            const V3 middle = { static_cast<float>(flock.x - eye.x), static_cast<float>(flock.y - eye.y), height->second.z + flock.height - eye.z };
            const V3 carried = flock.wedge ? V3{ std::cos(flock.heading), std::sin(flock.heading), 0.0f } * 15.0f : V3{};
            for (int32_t n = 0; n < flock.count; ++n) {
                const V3 was = BirdLife::At(flock, n, clock - 0.25), is = BirdLife::At(flock, n, clock), next = BirdLife::At(flock, n, clock + 0.25);
                const V3 at = middle + is, before = (is - was) * 4.0f + carried, flies = (next - is) * 4.0f + carried;
                const float distance = std::sqrt(Dot(at, at));
                if (distance > BirdLife::kReach) continue;
                const DNFogInfo& fog = DayNight::g_dnInfo.m_fog;
                const float clear = fog.m_end > fog.m_start ? std::clamp((fog.m_end - distance) / (fog.m_end - fog.m_start), 0.0f, 1.0f) : 1.0f;
                const float opacity = awake * s_there * flock.there * clear * std::exp(-distance / 700.0f) * (1.0f - Smooth(BirdLife::kReach * 0.75f, BirdLife::kReach, distance));
                // It turns by leaning: the tangent of the lean is the turn's pull over the weight's.
                const float pull = (before.x * flies.y - before.y * flies.x) * 4.0f / std::max(std::sqrt(Dot(flies, flies)), 1.0f);
                BirdLife::PutBird(s_drawn, scene, at, (before + flies) * 0.5f, -std::atan(std::clamp(pull / 10.7f, -1.2f, 1.2f)), flock.bird, BirdLife::Beat(flock, n, clock), Unit(n, static_cast<int32_t>(flock.key), 951), opacity);
                ++seen;
            }
        }
        for (auto height = s_heights.begin(); height != s_heights.end();) height = std::fabs(clock - height->second.seen) > 60.0 ? s_heights.erase(height) : std::next(height);
        return seen;
    }

    // Around the camera; it lands on roofs as the rain does.
    void Hail(const Scene& scene, V3 eye, double now, float much, V3 wind) {
        if (!::World::s_weather || !::World::s_weather->m_grid) return;
        const int32_t count = static_cast<int32_t>(kStones * much);
        const V3 falls = { wind.x * 3.0f, wind.y * 3.0f, -kHailFall };
        for (int32_t n = 0; n < count; ++n) {
            const Hailstone stone = HailAt(n, now, eye.x, eye.y);
            if (stone.opacity <= 0.0f) continue;
            const C3Vector above(eye.x + stone.x, eye.y + stone.y, eye.z + 30.0f);
            const float ground = ::World::s_weather->m_grid->GetHeight(&above);
            if (ground == FLT_MAX || std::fabs(ground - eye.z) > 60.0f) continue;
            V3 at = { stone.x + stone.slide * std::cos(stone.way), stone.y + stone.slide * std::sin(stone.way), ground - eye.z + 0.03f + stone.lift };
            if (stone.fall > 0.0f) at = at - V3{ falls.x, falls.y, 0.0f } * stone.fall;
            PutHail(s_drawn, scene, at, stone.fall > 0.0f ? falls : V3{}, Unit(n, 3, 970), stone.opacity);
        }
    }
}

void HD::Nature::RegisterCVars() {
    if (s_flowers) return;
    s_flowers = OptionCVars::Register("natureFlowers", "Nature: blossoms on the grass, which glow a little at night (Lumenveil and Azeroth Remastered)", "1");
    s_butterflies = OptionCVars::Register("natureButterflies", "Nature: butterflies over meadows by day", "1");
    s_dragonflies = OptionCVars::Register("natureDragonflies", "Nature: dragonflies over ponds and rivers by day", "1");
    s_pollen = OptionCVars::Register("naturePollen", "Nature: pollen and dandelion seeds on the wind by day", "1");
    s_leaves = OptionCVars::Register("natureLeaves", "Nature: leaves fall from the trees", "1");
    s_birds = OptionCVars::Register("natureBirds", "Nature: birds in the sky by day: flocks, wedges of geese, eagles, gulls, crows, vultures", "1");
    s_density = OptionCVars::Register("natureDensity", "Nature: how many of them all, 0.25 to 3", "1");
    s_glow = OptionCVars::Register("natureGlow", "Nature: how bright the blossoms glow at night, 0 to 3", "1");
    s_info = CVar::Register("natureInfo", "Nature: status", 0, "off", nullptr, CATEGORY_GRAPHICS, false, nullptr, false);
}

void HD::Nature::World(Visuals::Mode pack) {
    if (Visuals::Current() != pack) return;
    static CVar* const s_lumenveil = CVar::Lookup("lumenveil");
    const bool flowers = OptionCVars::Bool(s_flowers, false), butterflies = OptionCVars::Bool(s_butterflies, false), dragonflies = OptionCVars::Bool(s_dragonflies, false);
    const bool pollen = OptionCVars::Bool(s_pollen, false), leaves = OptionCVars::Bool(s_leaves, false);
    const bool birds = OptionCVars::Bool(s_birds, false);
    const float hail = StormFronts::Here().hail;
    if (!(flowers || butterflies || dragonflies || pollen || leaves || birds || hail > 0.0f) || (pack == Visuals::Lumenveil && !OptionCVars::Bool(s_lumenveil, true))) {
        Info("off");
        return;
    }
    if (s_liquidTypeId) {
        Info("resting: the camera is under water");
        return;
    }
    GxEffects::Device* device = GxEffects::Get();
    const HD::Camera& camera = HD::CurrentCamera();
    const float* p = camera.projection;
    uint32_t width = 0;
    uint32_t height = 0;
    if (!device || !device->TargetSize(width, height)) {
        Info("no post passes on this graphics API (Vulkan only)");
        return;
    }
    // A perspective with the engine's OpenGL depth terms (_34 = 1), as both packs need.
    if (!camera.valid || !(camera.maxZ > camera.minZ) || p[0] == 0.0f || p[5] == 0.0f || std::fabs(p[11] - 1.0f) > 1e-3f || std::fabs(p[15]) > 1e-3f || !(p[14] < 0.0f)) {
        Info("no usable camera this frame");
        return;
    }

    Scene scene;
    std::copy(camera.view, camera.view + 16, scene.view);
    scene.projection[0] = p[0];
    scene.projection[1] = p[5];
    scene.projection[2] = p[8];
    scene.projection[3] = p[9];
    scene.pixels = std::fabs(p[5]) * camera.height * 0.5f;
    {
        // The light the grass has (CDetailDoodad::InitializeShaderConstants).
        C3Vector sun(0.0f, 0.0f, 0.0f), ambient, diffuse, specular;
        CM2Lighting lighting(sun);
        lighting.AddLight(&CMap::s_mapLight->m_light);
        const bool lit = lighting.GetSunLight(sun, ambient, diffuse, specular) != 0;
        scene.toSun = lit ? Unit3(From(sun) * -1.0f) : V3{ 0.0f, 0.0f, 1.0f };
        scene.ambient = lit ? From(ambient) : V3{ 1.0f, 1.0f, 1.0f };
        scene.diffuse = lit ? From(diffuse) : V3{};
    }

    const double now = std::chrono::duration<double>(std::chrono::steady_clock::now().time_since_epoch()).count();
    const float day = DayNight::g_dnInfo.m_dayProgression;
    const float weather = ::World::s_weather && std::isfinite(::World::s_weather->m_intensity) ? ::World::s_weather->m_intensity : 0.0f;
    const float active = Day(day) * (1.0f - std::clamp(weather * 1.5f, 0.0f, 1.0f));
    const float density = OptionCVars::Float(s_density, 0.25f, 3.0f, 1.0f);
    const float strength = std::clamp(LivingWind::Strength(), 0.0f, 1.0f), heading = LivingWind::HeadingDegrees() * kPi / 180.0f;
    const V3 wind = V3{ std::cos(heading), std::sin(heading), 0.0f } * (0.25f + 1.4f * strength);
    const double elapsed = std::clamp(now - s_last, 0.0, 0.25);
    s_last = now;
    s_drift[0] += wind.x * elapsed;
    s_drift[1] += wind.y * elapsed;

    const C3Vector& view = CWorldScene::s_activeWorldView;
    const V3 eye = { view.x, view.y, view.z };
    s_drawn.clear();
    HD::Meadow::Begin();
    if (flowers) Blossoms(scene, eye, now, density, FireflySwarm::Night(day) * OptionCVars::Float(s_glow, 0.0f, 3.0f, 1.0f));
    if ((butterflies || dragonflies) && active > 0.0f) Fliers(scene, eye, now, density, active, butterflies, dragonflies);
    if (pollen && active > 0.0f) Pollen(scene, eye, now, density, active);
    if (leaves) Leaves(scene, eye, now, density, wind, strength);
    const float awake = BirdLife::Awake(day) * (1.0f - Smooth(0.25f, 0.5f, std::max(weather, StormFronts::Here().gale)));
    const uint32_t flying = birds && awake > 0.0f && StormFronts::OpenAir(s_mapId) ? Birds(scene, eye, density, awake, static_cast<float>(elapsed)) : 0;
    if (hail > 0.0f) Hail(scene, eye, now, hail, wind);

    char text[sizeof s_lastInfo];
    std::snprintf(text, sizeof text, "%u quads on screen, %u trees with leaves, %u birds%s", static_cast<uint32_t>(std::min<size_t>(s_drawn.size(), kMaxDrawn)), static_cast<uint32_t>(s_trees.size()), flying, active > 0.0f ? "" : ", the day's fliers rest");
    if (s_drawn.empty()) {
        Info(text);
        return;
    }
    if (!Ready(device, width, height)) {
        Info("the programs or textures could not be made");
        return;
    }
    if (s_drawn.size() > kMaxDrawn) {
        std::nth_element(s_drawn.begin(), s_drawn.begin() + kMaxDrawn, s_drawn.end(), [](const Sprite& a, const Sprite& b) { return a.at[2] < b.at[2]; });
        s_drawn.resize(kMaxDrawn);
    }
    Order(s_drawn);
    static float s_table[kSpriteRows][kMaxDrawn][4];
    for (size_t n = 0; n < s_drawn.size(); ++n) {
        const float* from = reinterpret_cast<const float*>(&s_drawn[n]);
        for (uint32_t row = 0; row < kSpriteRows; ++row) std::copy(from + row * 4, from + row * 4 + 4, s_table[row][n]);
    }

    // The device maps the projection's -1..1 depth onto the viewport's range: depth = atInfinity + perInverseZ / z.
    const float span = camera.maxZ - camera.minZ;
    const float constants[2][4] = {
        { p[0], p[5], p[8], p[9] },
        { camera.minZ + span * (1.0f + p[10]) * 0.5f, span * p[14] * 0.5f, camera.minZ + span * 0.99999f, 0.0f },
    };
    State& st = s_state;
    GxEffects::Pass pass;
    pass.x = static_cast<int32_t>(camera.x);
    pass.y = static_cast<int32_t>(camera.y);
    pass.width = static_cast<uint32_t>(camera.width);
    pass.height = static_cast<uint32_t>(camera.height);
    pass.program = st.fragment;
    pass.vertexProgram = st.vertex;
    pass.points = static_cast<uint32_t>(s_drawn.size()) * 6;
    pass.triangles = true;
    pass.textures[0].texture = st.table;
    pass.textures[1].texture = st.depth;
    pass.constants = constants;
    pass.constantRows = 2;
    pass.blend = GxEffects::Blend::Premultiplied;
    pass.writeMask = 0x7;
    // shortcut: with the fireflies out the depth is copied twice a frame, share one copy if that ever shows
    const bool ok = device->Upload(st.table, s_table) && device->CopyDepth(st.depth) && device->Draw(pass);
    Info(ok ? text : "a copy or the draw failed");
}
