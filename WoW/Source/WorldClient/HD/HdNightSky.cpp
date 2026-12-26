// Not in the original binary. See HdNightSky.h; what is in the sky and where is NightSky.h.
#include "WoW/Source/WorldClient/HD/HdNightSky.h"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <vector>

#include "Engine/Source/ConsoleBase/ConsoleVar.h"
#include "Engine/Source/Gx/CGxDevice/CGxDevice.h"
#include "Engine/Source/Gx/Gx.h"
#include "Engine/Source/Gx/GxEffects.h"
#include "Engine/Source/Tempest/C44Matrix.h"
#include "Engine/Source/Tempest/CRect.h"
#include "WoW/Source/Ui/OptionCVars.h"
#include "WoW/Source/Ui/Visuals.h"
#include "WoW/Source/WorldClient/DayNight.h"
#include "WoW/Source/WorldClient/DayNight__DNInfo.h"
#include "WoW/Source/WorldClient/HD/NightSky.h"
#include "WoW/Source/WorldClient/MapWeather.h"
#include "WoW/Source/WorldClient/World.h"

namespace {
#include "WoW/Source/WorldClient/HD/Shaders/NightSkySpirv.inc"

    using namespace NightSky;

    constexpr uint32_t kMapWidth = 2048, kMapHeight = 1024;
    constexpr uint32_t kMovingSprites = 16;
    constexpr uint32_t kRows = 11;

    struct State {
        GxEffects::Device* device = nullptr;
        const GxEffects::Program* spriteVertex = nullptr;
        const GxEffects::Program* spriteFragment = nullptr;
        const GxEffects::Program* skyFragment = nullptr;
        GxEffects::Texture* stars = nullptr;
        GxEffects::Texture* moving = nullptr;       // shooting stars and the comet, new each frame
        GxEffects::Texture* map = nullptr;          // the Milky Way and nebulae
        GxEffects::Texture* depth = nullptr;
        uint32_t starCount = 0;
        uint32_t spriteCount = 0;                   // with the constellations' lines
        uint32_t width = 0;
        uint32_t height = 0;
        bool failed = false;
    };

    State s_state;
    CVar* s_enabled = nullptr;
    CVar* s_starLight = nullptr;
    CVar* s_nebulaLight = nullptr;
    CVar* s_meteors = nullptr;
    CVar* s_lines = nullptr;
    CVar* s_comet = nullptr;
    CVar* s_info = nullptr;
    char s_lastInfo[128] = {};

    void Info(const char* value) {
        if (s_info && std::strcmp(s_lastInfo, value)) {
            std::snprintf(s_lastInfo, sizeof s_lastInfo, "%s", value);
            s_info->Set(s_lastInfo, true, false, false, false);
        }
    }

    // Sprites as the shaders read them: three texels each, `columns` to a block of three rows.
    std::vector<float> Table(const Sprite* sprites, size_t count, uint32_t columns, uint32_t rows) {
        std::vector<float> texels(columns * rows * 4);
        for (size_t n = 0; n < count; ++n) {
            const float* from = reinterpret_cast<const float*>(&sprites[n]);
            for (size_t part = 0; part < 3; ++part) {
                std::copy(from + part * 4, from + part * 4 + 4, &texels[((n / columns * 3 + part) * columns + n % columns) * 4]);
            }
        }
        return texels;
    }

    // Everything but the depth copy, once a device.
    bool Make(GxEffects::Device* device) {
        State& st = s_state;
        const GxEffects::Program* nebula = device->CreateProgram(kNebulaFrag, sizeof kNebulaFrag, "Night sky map");
        st.spriteVertex = device->CreateProgram(kNightSpriteVert, sizeof kNightSpriteVert, "Night sky sprites vertex");
        st.spriteFragment = device->CreateProgram(kNightSpriteFrag, sizeof kNightSpriteFrag, "Night sky sprites");
        st.skyFragment = device->CreateProgram(kNightSkyFrag, sizeof kNightSkyFrag, "Night sky");
        st.stars = device->CreateTexture(kColumns, kTableRows, GxEffects::Format::RGBA32F, false);
        st.moving = device->CreateTexture(kMovingSprites, 3, GxEffects::Format::RGBA32F, false);
        st.map = device->CreateTexture(kMapWidth, kMapHeight, GxEffects::Format::RGBA16F, true);
        if (!nebula || !st.spriteVertex || !st.spriteFragment || !st.skyFragment || !st.stars || !st.moving || !st.map) return false;

        const Catalogue catalogue = MakeCatalogue();
        if (catalogue.sprites.size() > kColumns * (kTableRows / 3)) return false;
        st.starCount = catalogue.stars;
        st.spriteCount = static_cast<uint32_t>(catalogue.sprites.size());
        const float zero[1][4] = {};
        GxEffects::Pass bake;
        bake.constants = zero;
        bake.constantRows = 1;
        bake.target = st.map;
        bake.program = nebula;
        return device->Upload(st.stars, Table(catalogue.sprites.data(), catalogue.sprites.size(), kColumns, kTableRows).data()) && device->Draw(bake);
    }

    bool Ready(GxEffects::Device* device, uint32_t width, uint32_t height) {
        State& st = s_state;
        if (device != st.device) {
            // A new device: what the old one made is gone with it.
            st = State();
            st.device = device;
        }
        if (st.failed) return false;
        if (!st.starCount && !Make(device)) {
            st.failed = true;
            return false;
        }
        if (st.width != width || st.height != height) {
            device->Destroy(st.depth);
            st.depth = device->CreateTexture(width, height, GxEffects::Format::Depth, false);
            st.width = width;
            st.height = height;
        }
        return st.depth != nullptr;
    }

    void Row(float* row, float x, float y, float z, float w) {
        row[0] = x;
        row[1] = y;
        row[2] = z;
        row[3] = w;
    }

    void SetFrame(float constants[kRows][4], const Frame& frame) {
        Row(constants[6], frame.x.x, frame.x.y, frame.x.z, 0.0f);
        Row(constants[7], frame.y.x, frame.y.y, frame.y.z, 0.0f);
        Row(constants[8], frame.z.x, frame.z.y, frame.z.z, 0.0f);
    }
}

void HD::NightSkyLayer::RegisterCVars() {
    if (s_enabled) return;
    s_enabled = OptionCVars::Register("nightSky", "Night sky: stars, constellations, Milky Way, nebulae, shooting stars and comets (Lumenveil and Azeroth Remastered); 0 = the stock stars", "1");
    s_starLight = OptionCVars::Register("nightSkyStars", "Night sky: brightness of the stars, 0.25 to 3", "1");
    s_nebulaLight = OptionCVars::Register("nightSkyNebula", "Night sky: brightness of the Milky Way and nebulae, 0 to 3", "1");
    s_meteors = OptionCVars::Register("nightSkyMeteors", "Night sky: how many shooting stars, 0 to 3", "1");
    s_lines = OptionCVars::Register("nightSkyLines", "Night sky: 1 = lines join the stars of the constellations", "0");
    s_comet = OptionCVars::Register("nightSkyComet", "Night sky: comet, 0 = never, 1 = on the nights one is due, 2 = always", "1");
    s_info = CVar::Register("nightSkyInfo", "Night sky: status", 0, "off", nullptr, CATEGORY_GRAPHICS, false, nullptr, false);
}

bool HD::NightSkyLayer::Render(const CRect& rect) {
    if (!OptionCVars::Bool(s_enabled, false) || Visuals::Current() == Visuals::Stock) {
        Info("off");
        return false;
    }
    GxEffects::Device* device = GxEffects::Get();
    uint32_t width = 0, height = 0;
    if (!device || !g_theGxDevicePtr || !device->TargetSize(width, height)) {
        Info("Vulkan only: the stock stars are drawn");
        return false;
    }
    // By day too: the driver compiles the map's program while the world loads in, not as a hitch at dusk.
    if (!Ready(device, width, height)) {
        Info("the programs or textures could not be made: the stock stars are drawn");
        return false;
    }
    const DayNight::DNInfo& info = DayNight::g_dnInfo;
    const float weather = World::s_weather && std::isfinite(World::s_weather->m_intensity) ? World::s_weather->m_intensity : 0.0f;
    const float out = Night(info.m_dayProgression) * (1.0f - std::clamp(weather * 1.5f, 0.0f, 1.0f));
    if (out <= 0.0f) {
        Info("day or bad weather");
        return true;
    }
    const auto& p = g_theGxDevicePtr->m_projection;
    if (!std::isfinite(p.a0) || !std::isfinite(p.b1) || p.a0 == 0.0f || p.b1 == 0.0f || std::fabs(p.c3 - 1.0f) > 0.001f) return false;

    // The view's and this sky portal's rectangles in target pixels, as VolumetricClouds::Render has them.
    const auto& viewport = g_theGxDevicePtr->m_viewport;
    const bool target = g_theGxDevicePtr->m_textureTarget[0].m_texture || g_theGxDevicePtr->m_textureTarget[1].m_texture;
    const auto pixel = [](float v, uint32_t size) { return std::clamp(std::floor(v * size + 0.5f), 0.0f, static_cast<float>(size)); };
    const float x0 = pixel(viewport.m_x.m_l, width), x1 = pixel(viewport.m_x.m_h, width);
    const float y0 = pixel(target ? viewport.m_y.m_l : 1.0f - viewport.m_y.m_h, height);
    const float y1 = pixel(target ? viewport.m_y.m_h : 1.0f - viewport.m_y.m_l, height);
    const float left = pixel(rect.minX, width), right = pixel(rect.maxX, width);
    const float top = pixel(target ? rect.minY : 1.0f - rect.maxY, height), bottom = pixel(target ? rect.maxY : 1.0f - rect.minY, height);
    if (x1 <= x0 || y1 <= y0 || right <= left || bottom <= top) return true;

    State& st = s_state;
    const double utc = std::chrono::duration<double>(std::chrono::system_clock::now().time_since_epoch()).count();
    const double days = static_cast<double>(info.m_day) + info.m_dayProgression;
    const Frame turned = Turned(days);
    C44Matrix view;
    GxXformView(view);
    float constants[kRows][4];
    Row(constants[0], x0, y0, x1 - x0, y1 - y0);
    Row(constants[1], 2.0f / p.a0, -2.0f / p.b1, (-1.0f - p.c0) / p.a0, (1.0f - p.c1) / p.b1);
    Row(constants[2], static_cast<float>(width), static_cast<float>(height), viewport.m_z.m_l, static_cast<float>(std::fmod(utc, 3600.0)));
    Row(constants[3], view.a0, view.b0, view.c0, 0.0f);
    Row(constants[4], view.a1, view.b1, view.c1, 0.0f);
    Row(constants[5], view.a2, view.b2, view.c2, 0.0f);
    SetFrame(constants, turned);
    Row(constants[9], left, top, right - left, bottom - top);
    Row(constants[10], out * OptionCVars::Float(s_starLight, 0.25f, 3.0f, 1.0f), out * OptionCVars::Float(s_nebulaLight, 0.0f, 3.0f, 1.0f),
        0.5f * (y1 - y0) * std::fabs(p.b1) * kDegree, 0.0f);

    GxEffects::Pass pass;
    pass.x = static_cast<int32_t>(left);
    pass.y = static_cast<int32_t>(top);
    pass.width = static_cast<uint32_t>(right - left);
    pass.height = static_cast<uint32_t>(bottom - top);
    pass.constants = constants;
    pass.constantRows = kRows;
    pass.blend = GxEffects::Blend::Add;
    pass.writeMask = 0x7;
    pass.textures[1].texture = st.depth;
    // shortcut: with volumetric clouds on the depth is copied twice a frame, share the copy if it shows up in a profile
    bool ok = device->CopyDepth(st.depth);
    if (ok && constants[10][1] > 0.0f) {
        pass.program = st.skyFragment;
        pass.textures[0].texture = st.map;
        pass.textures[0].linear = true;
        pass.textures[0].wrap = true;
        ok = device->Draw(pass);
        pass.textures[0] = {};
    }
    pass.program = st.spriteFragment;
    pass.vertexProgram = st.spriteVertex;
    pass.triangles = true;
    if (ok) {
        pass.textures[0].texture = st.stars;
        pass.points = 6 * (OptionCVars::Bool(s_lines, false) ? st.spriteCount : st.starCount);
        ok = device->Draw(pass);
    }

    Sprite moving[kMovingSprites];
    uint32_t count = 0;
    const int32_t comet = OptionCVars::Int(s_comet, 0, 2, 1);
    const float cometLight = comet == 2 ? 1.0f : comet == 1 ? CometLight(utc / 86400.0) : 0.0f;
    if (cometLight > 0.0f) {
        Comet(utc / 86400.0, cometLight, moving);
        count = kCometSprites;
        for (uint32_t n = 0; n < count; ++n) {
            moving[n].head = turned.ToWorld(moving[n].head);
            moving[n].tail = turned.ToWorld(moving[n].tail);
        }
    }
    const bool meteor = Meteor(utc, OptionCVars::Float(s_meteors, 0.0f, 3.0f, 1.0f), moving[count]);
    count += meteor;
    if (ok && count) {
        SetFrame(constants, { { 1, 0, 0 }, { 0, 1, 0 }, { 0, 0, 1 } });
        pass.textures[0].texture = st.moving;
        pass.points = 6 * count;
        ok = device->Upload(st.moving, Table(moving, count, kMovingSprites, 3).data()) && device->Draw(pass);
    }
    char text[sizeof s_lastInfo];
    std::snprintf(text, sizeof text, "on, %d%% out%s%s", static_cast<int>(out * 100.0f + 0.5f), cometLight > 0.0f ? ", comet" : "", meteor ? ", shooting star" : "");
    Info(ok ? text : "a copy or the draw failed");
    return ok;
}
