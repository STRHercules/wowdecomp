// Not in the original binary. See HdStorm.h.
#include "WoW/Source/WorldClient/HD/HdStorm.h"

#include <algorithm>
#include <cmath>

#include "Engine/Source/ConsoleBase/ConsoleVar.h"
#include "Engine/Source/Gx/GxEffects.h"
#include "WoW/Source/Ui/OptionCVars.h"
#include "WoW/Source/WorldClient/DayNight.h"
#include "WoW/Source/WorldClient/DayNight__DNInfo.h"
#include "WoW/Source/WorldClient/HD/HdCamera.h"
#include "WoW/Source/WorldClient/HD/StormView.h"
#include "WoW/Source/WorldClient/MapWeather.h"
#include "WoW/Source/WorldClient/StormFronts.h"
#include "WoW/Source/WorldClient/World.h"

namespace {
#include "WoW/Source/WorldClient/HD/Shaders/StormSpirv.inc"

    struct State {
        GxEffects::Device* device = nullptr;
        const GxEffects::Program* program = nullptr;
        GxEffects::Texture* noise = nullptr;
        GxEffects::Texture* depth = nullptr;
        uint32_t width = 0;
        uint32_t height = 0;
        bool failed = false;
    };

    State s_state;

    bool Ready(GxEffects::Device* device, uint32_t width, uint32_t height) {
        State& st = s_state;
        if (device != st.device) {
            // A new device: what the old one made is gone with it.
            st = State();
            st.device = device;
        }
        if (st.failed) return false;
        if (!st.program) {
            const std::vector<uint32_t> texels = StormView::NoiseTexels();
            const void* levels[] = { texels.data() };
            st.program = device->CreateProgram(kStormFrag, sizeof kStormFrag, "Storms");
            st.noise = device->CreateFilled(StormView::kNoiseSize, StormView::kNoiseSize, 1, GxEffects::Format::BGRA8, levels);
            if (!st.program || !st.noise) {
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

    void Colour(float to[3], const CImVector& from) {
        to[0] = from.r / 255.0f;
        to[1] = from.g / 255.0f;
        to[2] = from.b / 255.0f;
    }
}

void HD::StormLayer::World(Visuals::Mode pack) {
    if (Visuals::Current() != pack || s_liquidTypeId) return;
    static CVar* const s_lumenveil = CVar::Lookup("lumenveil");
    if (pack == Visuals::Lumenveil && !OptionCVars::Bool(s_lumenveil, true)) return;
    const StormFronts::View* view = StormFronts::Current();
    GxEffects::Device* device = GxEffects::Get();
    uint32_t width = 0, height = 0;
    if (!view || !device || !device->TargetSize(width, height)) return;
    const HD::Camera& camera = HD::CurrentCamera();

    const C3Vector& eye = CWorldScene::s_activeWorldView;
    const DayNight::DNInfo& info = DayNight::g_dnInfo;
    StormView::Look look = {};
    look.camera[0] = eye.x;
    look.camera[1] = eye.y;
    look.camera[2] = eye.z;
    look.ground = view->ground;
    look.yield = view->yield;
    look.dust = view->kind == Storms::Kind::Dust;
    look.overcast = World::s_weather ? std::clamp(4.0f * World::s_weather->m_fogIntensity, 0.0f, 1.0f) : 0.0f;    // a quarter is closed, whoever sends it
    look.seconds = view->seconds;
    Colour(look.fog, info.m_fog.m_color);
    Colour(look.light, info.m_light1.m_diffuse);
    HD::Greyed(look.fog);
    static CVar* const s_flash = CVar::Lookup("stormFlash");
    const float flash = OptionCVars::Float(s_flash, 0.0f, 1.0f, 1.0f);
    std::vector<StormView::Lit> bolts;
    for (const StormFronts::Bolt& bolt : view->bolts) bolts.push_back({ bolt.strike, bolt.light * flash });

    float rows[StormView::kRows][4] = {};
    if (!StormView::Fill(look, view->storms, bolts, rows)) return;
    if (!HD::RayRows(camera, static_cast<float>(std::fmod(view->seconds, 3600.0)), rows)) return;
    if (!Ready(device, width, height)) return;
    GxEffects::Pass pass;
    pass.x = static_cast<int32_t>(camera.x);
    pass.y = static_cast<int32_t>(camera.y);
    pass.width = static_cast<uint32_t>(camera.width);
    pass.height = static_cast<uint32_t>(camera.height);
    pass.program = s_state.program;
    pass.textures[0] = { s_state.noise, nullptr, true, true };
    pass.textures[1] = { s_state.depth };
    pass.constants = rows;
    pass.constantRows = StormView::kRows;
    pass.blend = GxEffects::Blend::Premultiplied;
    pass.writeMask = 0x7;
    if (device->CopyDepth(s_state.depth)) device->Draw(pass);
}
