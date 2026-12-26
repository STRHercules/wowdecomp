// Not in the original binary. See HdFireflies.h; how they fly and glow is FireflySwarm.h.
#include "WoW/Source/WorldClient/HD/HdFireflies.h"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <vector>

#include "Engine/Source/ConsoleBase/ConsoleVar.h"
#include "Engine/Source/Gx/GxEffects.h"
#include "WoW/Source/Ui/OptionCVars.h"
#include "WoW/Source/WorldClient/DayNight.h"
#include "WoW/Source/WorldClient/DayNight__DNInfo.h"
#include "WoW/Source/WorldClient/HD/FireflySwarm.h"
#include "WoW/Source/WorldClient/HD/HdCamera.h"
#include "WoW/Source/WorldClient/HD/HdMeadow.h"
#include "WoW/Source/WorldClient/Map.h"
#include "WoW/Source/WorldClient/MapWeather.h"
#include "WoW/Source/WorldClient/Types.h"
#include "WoW/Source/WorldClient/World.h"

namespace {
#include "WoW/Source/WorldClient/HD/Shaders/Spirv.inc"

    using namespace FireflySwarm;
    static_assert(FireflySwarm::kCell == HD::Meadow::kCell && FireflySwarm::kReach + 2 * kCell < HD::Meadow::kReach);

    constexpr uint32_t kMaxDrawn = 1024;            // on screen at once; past it the farthest are left out
    constexpr double kFadeInSeconds = 2.0;

    // One firefly as the shaders read it: a column of the table.
    struct Drawn {
        float at[4];                                // view space, glow
        float light[4];                             // colour, reach in yards
        float depth;
    };

    struct State {
        GxEffects::Device* device = nullptr;
        const GxEffects::Program* vertex = nullptr;
        const GxEffects::Program* fragment = nullptr;
        GxEffects::Texture* table = nullptr;
        GxEffects::Texture* depth = nullptr;
        GxEffects::Texture* scene = nullptr;
        uint32_t width = 0;
        uint32_t height = 0;
        bool failed = false;
    };

    State s_state;
    std::vector<Drawn> s_drawn;
    CVar* s_enabled = nullptr;
    CVar* s_density = nullptr;
    CVar* s_brightness = nullptr;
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
            st.vertex = device->CreateProgram(kFirefliesVert, sizeof kFirefliesVert, "Fireflies vertex");
            st.fragment = device->CreateProgram(kFirefliesFrag, sizeof kFirefliesFrag, "Fireflies");
            st.table = device->CreateTexture(kMaxDrawn, 2, GxEffects::Format::RGBA32F, false);
            if (!st.vertex || !st.fragment || !st.table) {
                st.failed = true;
                return false;
            }
        }
        if (st.width != width || st.height != height) {
            device->Destroy(st.depth);
            device->Destroy(st.scene);
            st.depth = device->CreateTexture(width, height, GxEffects::Format::Depth, false);
            st.scene = device->CreateTexture(width, height, GxEffects::Format::BGRA8, true);
            st.width = width;
            st.height = height;
        }
        return st.depth && st.scene;
    }

    // Night, less in rain, snow and sandstorms.
    float Activity() {
        const float weather = World::s_weather && std::isfinite(World::s_weather->m_intensity) ? World::s_weather->m_intensity : 0.0f;
        return Night(DayNight::g_dnInfo.m_dayProgression) * (1.0f - std::clamp(weather * 1.5f, 0.0f, 1.0f));
    }

    // Every firefly in reach that the camera sees, into s_drawn.
    void Gather(const HD::Camera& camera, double now, float density, float strength) {
        s_drawn.clear();
        HD::Meadow::Begin();
        const C3Vector eye = CWorldScene::s_activeWorldView;
        const float* view = camera.view;
        const float* p = camera.projection;
        const int32_t ei = static_cast<int32_t>(std::floor(eye.x / kCell)), ej = static_cast<int32_t>(std::floor(eye.y / kCell));
        const int32_t reach = static_cast<int32_t>(kReach / kCell) + 1;
        for (int32_t i = ei - reach; i <= ei + reach; ++i) {
            for (int32_t j = ej - reach; j <= ej + reach; ++j) {
                const HD::Meadow::Cell* home = HD::Meadow::At(i, j, now);
                if (!home || !home->home) continue;
                const HD::Meadow::Cell& cell = *home;
                const float fadeIn = Smooth(0.0f, 1.0f, static_cast<float>((now - cell.since) / kFadeInSeconds));
                for (int32_t slot = 0; slot < kSlots; ++slot) {
                    if (!Exists(i, j, slot, density)) continue;
                    const Fly fly = At(i, j, slot, now);
                    const float ground = cell.GroundAt(fly.x, fly.y);
                    const float dx = fly.x - eye.x, dy = fly.y - eye.y, dz = std::max(ground, cell.water) + fly.height - eye.z;
                    const float distance = std::sqrt(dx * dx + dy * dy + dz * dz);
                    // Haze: they are drawn over either pack's fog.
                    const float glow = fly.glow * strength * fadeIn * (1.0f - Smooth(kReach - kReachFade, kReach, distance)) * std::exp(-distance / 120.0f);
                    if (glow <= 0.004f) continue;
                    // Far ones light too little ground to see: only their halo is drawn.
                    const float reachYards = kLightYards + (kHaloYards - kLightYards) * Smooth(40.0f, 65.0f, distance);
                    Drawn d;
                    d.at[0] = dx * view[0] + dy * view[4] + dz * view[8];
                    d.at[1] = dx * view[1] + dy * view[5] + dz * view[9];
                    d.at[2] = dx * view[2] + dy * view[6] + dz * view[10];
                    d.at[3] = glow;
                    const float edge = d.at[2] + reachYards;    // the far side of its reach, where the view is widest
                    if (edge <= 0.0f || std::fabs(d.at[0] * p[0] + d.at[2] * p[8]) > edge * (1.0f + std::fabs(p[8])) + reachYards * std::fabs(p[0])
                        || std::fabs(d.at[1] * p[5] + d.at[2] * p[9]) > edge * (1.0f + std::fabs(p[9])) + reachYards * std::fabs(p[5])) {
                        continue;
                    }
                    std::copy(fly.colour, fly.colour + 3, d.light);
                    d.light[3] = reachYards;
                    d.depth = distance;
                    s_drawn.push_back(d);
                }
            }
        }
        if (s_drawn.size() > kMaxDrawn) {
            std::nth_element(s_drawn.begin(), s_drawn.begin() + kMaxDrawn, s_drawn.end(), [](const Drawn& a, const Drawn& b) { return a.depth < b.depth; });
            s_drawn.resize(kMaxDrawn);
        }
    }
}

void HD::Fireflies::RegisterCVars() {
    if (s_enabled) return;
    s_enabled = OptionCVars::Register("fireflies", "Fireflies over grass and undergrowth at night (Lumenveil and Azeroth Remastered)", "1");
    s_density = OptionCVars::Register("firefliesDensity", "Fireflies: how many, 0.25 to 3", "1");
    s_brightness = OptionCVars::Register("firefliesBrightness", "Fireflies: brightness of the glow and of the light on the ground, 0.1 to 3", "1");
    s_info = CVar::Register("firefliesInfo", "Fireflies: status", 0, "off", nullptr, CATEGORY_GRAPHICS, false, nullptr, false);
}

void HD::Fireflies::World(Visuals::Mode pack) {
    if (Visuals::Current() != pack) return;
    static CVar* const s_lumenveil = CVar::Lookup("lumenveil");
    if (!OptionCVars::Bool(s_enabled, false) || (pack == Visuals::Lumenveil && !OptionCVars::Bool(s_lumenveil, true))) {
        Info("off");
        return;
    }
    const float strength = Activity() * OptionCVars::Float(s_brightness, 0.1f, 3.0f, 1.0f);
    if (strength <= 0.0f || s_liquidTypeId) {
        Info(s_liquidTypeId ? "resting: the camera is under water" : "resting: day or bad weather");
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
    if (!Ready(device, width, height)) {
        Info("the programs or textures could not be made");
        return;
    }

    const double now = std::chrono::duration<double>(std::chrono::steady_clock::now().time_since_epoch()).count();
    Gather(camera, now, OptionCVars::Float(s_density, 0.25f, 3.0f, 1.0f), strength);
    char text[sizeof s_lastInfo];
    std::snprintf(text, sizeof text, "%u on screen", static_cast<uint32_t>(s_drawn.size()));
    if (s_drawn.empty()) {
        Info(text);
        return;
    }

    static float s_table[2][kMaxDrawn][4];
    for (size_t n = 0; n < s_drawn.size(); ++n) {
        std::memcpy(s_table[0][n], s_drawn[n].at, sizeof s_table[0][n]);
        std::memcpy(s_table[1][n], s_drawn[n].light, sizeof s_table[1][n]);
    }

    // The device maps the projection's -1..1 depth onto the viewport's range: depth = atInfinity + perInverseZ / z.
    const float span = camera.maxZ - camera.minZ;
    const float constants[3][4] = {
        { camera.x, camera.y, camera.width, camera.height },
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
    pass.textures[2].texture = st.scene;
    pass.constants = constants;
    pass.constantRows = 3;
    pass.blend = GxEffects::Blend::Add;
    pass.writeMask = 0x7;
    const bool ok = device->Upload(st.table, s_table) && device->CopyDepth(st.depth) && device->CopyColor(st.scene) && device->Draw(pass);
    Info(ok ? text : "a copy or the draw failed");
}
