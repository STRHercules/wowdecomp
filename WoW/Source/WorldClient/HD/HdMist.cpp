// Not in the original binary. See HdMist.h.
#include "WoW/Source/WorldClient/HD/HdMist.h"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstring>

#include "Engine/Source/ConsoleBase/ConsoleVar.h"
#include "Engine/Source/Gx/GxEffects.h"
#include "WoW/Source/Ui/OptionCVars.h"
#include "WoW/Source/WorldClient/DayNight.h"
#include "WoW/Source/WorldClient/DayNight__DNInfo.h"
#include "WoW/Source/WorldClient/HD/HdCamera.h"
#include "WoW/Source/WorldClient/HD/HdLand.h"
#include "WoW/Source/WorldClient/HD/MistView.h"
#include "WoW/Source/WorldClient/LivingWind.h"
#include "WoW/Source/WorldClient/Map.h"
#include "WoW/Source/WorldClient/StormFronts.h"
#include "WoW/Source/WorldClient/Types.h"
#include "WoW/Source/WorldClient/World.h"

namespace {
#include "WoW/Source/WorldClient/HD/Shaders/MistSpirv.inc"

    struct State {
        GxEffects::Device* device = nullptr;
        const GxEffects::Program* program = nullptr;
        const GxEffects::Program* blur = nullptr;
        GxEffects::Texture* noise = nullptr;
        GxEffects::Texture* land = nullptr;
        GxEffects::Texture* depth = nullptr;
        GxEffects::Texture* air = nullptr;      // the march, before it is smoothed
        uint32_t version = 0;       // of the land's map
        uint32_t width = 0;
        uint32_t height = 0;
        bool failed = false;
    };

    State s_state;
    CVar* s_morning = nullptr;
    CVar* s_rolling = nullptr;
    CVar* s_amount = nullptr;
    CVar* s_test = nullptr;
    CVar* s_info = nullptr;
    char s_lastInfo[160] = {};
    // Eased, so a zone's border or a doorway does not cut it off.
    float s_humidity = 0.0f;
    float s_inside = 0.0f;
    double s_airAt = -1.0e9;
    double s_last = 0.0;
    double s_drift[2] = {};
    int32_t s_map = -1;
    int32_t s_testKind = 0;
    GroundMist::Bank s_testBank = {};
    double s_testFrom = 0.0;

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
        if (!st.program) {
            const std::vector<uint32_t> texels = StormView::NoiseTexels();
            const void* levels[] = { texels.data() };
            st.program = device->CreateProgram(kMistFrag, sizeof kMistFrag, "Mist");
            st.blur = device->CreateProgram(kMistBlurFrag, sizeof kMistBlurFrag, "Mist blur");
            st.noise = device->CreateFilled(StormView::kNoiseSize, StormView::kNoiseSize, 1, GxEffects::Format::BGRA8, levels);
            st.land = device->CreateTexture(HD::Land::kSide, HD::Land::kSide, GxEffects::Format::RGBA32F, false);
            if (!st.program || !st.blur || !st.noise || !st.land) {
                st.failed = true;
                return false;
            }
        }
        if (st.width != width || st.height != height) {
            device->Destroy(st.depth);
            device->Destroy(st.air);
            st.depth = device->CreateTexture(width, height, GxEffects::Format::Depth, false);
            st.air = device->CreateTexture(width, height, GxEffects::Format::RGBA16F, true);
            st.width = width;
            st.height = height;
        }
        if (st.version != HD::Land::Version() && device->Upload(st.land, HD::Land::Texels())) st.version = HD::Land::Version();
        return st.depth && st.air && st.version;
    }

    void Colour(float to[3], const CImVector& from) {
        to[0] = from.r / 255.0f;
        to[1] = from.g / 255.0f;
        to[2] = from.b / 255.0f;
    }
}

void HD::Mist::RegisterCVars() {
    if (s_morning) return;
    s_morning = OptionCVars::Register("morningMist", "Mist: in the hollows and over water in the morning (Lumenveil and Azeroth Remastered)", "1");
    s_rolling = OptionCVars::Register("rollingFog", "Mist: banks of fog that roll over the land with the wind, by night and in the morning", "1");
    s_amount = OptionCVars::Register("mistAmount", "Mist: how thick it is, 0.25 to 2", "1");
    s_test = CVar::Register("mistTest", "Mist: 1 morning mist here and now, 2 a bank of fog rolls over you, 0 ends it", 0, "0", nullptr, CATEGORY_GRAPHICS, false, nullptr, false);
    s_info = CVar::Register("mistInfo", "Mist: status", 0, "off", nullptr, CATEGORY_GRAPHICS, false, nullptr, false);
}

void HD::Mist::World(Visuals::Mode pack) {
    if (Visuals::Current() != pack) return;
    static CVar* const s_lumenveil = CVar::Lookup("lumenveil");
    const bool morning = OptionCVars::Bool(s_morning, false), rolling = OptionCVars::Bool(s_rolling, false);
    const StormFronts::Weather& weather = StormFronts::Here();
    if ((!morning && !rolling && weather.gale <= 0.0f) || (pack == Visuals::Lumenveil && !OptionCVars::Bool(s_lumenveil, true))) {
        Info("off");
        return;
    }
    float player[3];
    if (s_liquidTypeId || !StormFronts::OpenAir(s_mapId) || !LivingWind::PlayerPosition(player)) {
        Info("none here");
        return;
    }
    const double steady = std::chrono::duration<double>(std::chrono::steady_clock::now().time_since_epoch()).count(), now = StormFronts::Clock();
    const float step = static_cast<float>(std::clamp(steady - s_last, 0.0, 0.25));
    s_last = steady;
    const C3Vector& eye = CWorldScene::s_activeWorldView;
    const float place[3] = { eye.x, eye.y, eye.z };
    if (steady - s_airAt > 0.5 || s_map != s_mapId) {
        float air = 0.0f, humidity = 0.0f;
        uint32_t zone = 0;
        if (LivingWind::Climate(air, humidity, zone)) {
            const float own = Storms::ZoneHumidity(zone);
            if (own >= 0.0f) humidity = own;
            s_humidity = s_map == s_mapId ? s_humidity + (humidity - s_humidity) * 0.08f : humidity;
            s_map = s_mapId;
        }
        s_airAt = steady;
    }
    const float open = LivingWind::RoofOpenness(place);
    if (open >= 0.0f) s_inside += ((1.0f - open) - s_inside) * std::min(step * 1.5f, 1.0f);
    const float wind = std::clamp(LivingWind::Strength(), 0.0f, 1.0f), blows = LivingWind::HeadingDegrees() * Storms::kPi / 180.0f;
    const float speed = 0.9f + 9.0f * wind * wind + 14.0f * weather.gale;
    s_drift[0] += std::cos(blows) * speed * step;
    s_drift[1] += std::sin(blows) * speed * step;

    const float day = DayNight::g_dnInfo.m_dayProgression, amount = OptionCVars::Float(s_amount, 0.25f, 2.0f, 1.0f);
    const float heading = LivingWind::PrevailingHeading(s_mapId), air = GroundMist::Air(s_humidity, wind, weather.fall);
    const int32_t test = OptionCVars::Int(s_test, 0, 2, 0);
    if (test != s_testKind) {
        s_testKind = test;
        s_testFrom = now;
        s_testBank = { player[0] - std::cos(heading) * 520.0, player[1] - std::sin(heading) * 520.0, 360.0f, 1.0f };
    }
    static std::vector<GroundMist::Bank> s_banks;
    s_banks.clear();
    if (rolling) GroundMist::Collect(s_mapId, heading, GroundMist::BankHour(day) * air, now, eye.x, eye.y, MistView::kFar, s_banks);
    if (test == 2) {
        GroundMist::Bank bank = s_testBank;
        bank.x += std::cos(heading) * 5.0 * (now - s_testFrom);
        bank.y += std::sin(heading) * 5.0 * (now - s_testFrom);
        s_banks.push_back(bank);
    }
    const float deep = GroundMist::At(s_banks, eye.x, eye.y);

    MistView::Look look = {};
    look.camera[0] = eye.x;
    look.camera[1] = eye.y;
    look.camera[2] = eye.z;
    const DayNight::DNInfo& info = DayNight::g_dnInfo;
    Colour(look.fog, info.m_fog.m_color);
    Colour(look.light, info.m_light1.m_diffuse);
    HD::Greyed(look.fog);
    const C3Vector& sun = DayNight::g_planets.m_sun.m_position;
    const float dx = sun.x - info.m_cameraPos.x, dy = sun.y - info.m_cameraPos.y, dz = sun.z - info.m_cameraPos.z, length = std::sqrt(dx * dx + dy * dy + dz * dz);
    if (length > 1.0f) StormView::Row(look.sun, dx / length, dy / length, dz / length, 0.0f);
    look.mist = test == 1 ? amount : morning ? GroundMist::Morning(day) * GroundMist::Today(s_mapId, now) * air * amount : 0.0f;
    // One sees some 70 yards in the worst of a blizzard, twice that in a sandstorm, more in a hurricane.
    look.haze = weather.gale * (weather.kind == Storms::Kind::Snow ? 0.015f : weather.kind == Storms::Kind::Dust ? 0.008f : 0.0035f * weather.fall);
    look.clear = 14.0f * s_inside;
    look.span = HD::Land::kSpan;
    look.drift[0] = s_drift[0];
    look.drift[1] = s_drift[1];
    for (GroundMist::Bank& bank : s_banks) bank.amount *= std::min(amount, 1.0f);

    HD::Land::Update();
    look.top = HD::Land::Top();
    char text[sizeof s_lastInfo];
    std::snprintf(text, sizeof text, "mist %d%%, %u banks of fog around, here %d%%, damp %d%%, wind %d%%", static_cast<int>(look.mist * 100.0f + 0.5f), static_cast<uint32_t>(s_banks.size()), static_cast<int>(deep * 100.0f + 0.5f), static_cast<int>(s_humidity * 100.0f + 0.5f), static_cast<int>(wind * 20.0f + 0.5f) * 5);
    Info(text);

    float rows[MistView::kRows][4] = {};
    GxEffects::Device* device = GxEffects::Get();
    uint32_t width = 0, height = 0;
    const HD::Camera& camera = HD::CurrentCamera();
    if (!MistView::Fill(look, s_banks, rows) || !device || !device->TargetSize(width, height) || !HD::RayRows(camera, static_cast<float>(std::fmod(now, 3600.0)), rows) || !Ready(device, width, height)) return;
    GxEffects::Pass pass;
    pass.target = s_state.air;
    pass.clear = true;
    pass.x = static_cast<int32_t>(camera.x);
    pass.y = static_cast<int32_t>(camera.y);
    pass.width = static_cast<uint32_t>(camera.width);
    pass.height = static_cast<uint32_t>(camera.height);
    pass.program = s_state.program;
    pass.textures[0] = { s_state.noise, nullptr, true, true };
    pass.textures[1] = { s_state.depth };
    pass.textures[2] = { s_state.land, nullptr, true, true };
    pass.constants = rows;
    pass.constantRows = MistView::kRows;
    if (!device->CopyDepth(s_state.depth) || !device->Draw(pass)) return;
    pass.target = nullptr;
    pass.clear = false;
    pass.program = s_state.blur;
    pass.textures[0] = { s_state.air };
    pass.textures[2] = {};
    pass.blend = GxEffects::Blend::Premultiplied;
    pass.writeMask = 0x7;
    device->Draw(pass);
}
