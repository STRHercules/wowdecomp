// Not in the original binary. See StormFronts.h.
#include "WoW/Source/WorldClient/StormFronts.h"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstring>

#include "Engine/Source/ConsoleBase/ConsoleVar.h"
#include "Engine/Source/Tempest/C3Vector.h"
#include "Engine/Source/Tempest/CImVector.h"
#include "WoW/Source/DB/DBClient/DBClient.h"
#include "WoW/Source/DB/Rec/MapRec.h"
#include "WoW/Source/ObjectMgrClient/ObjectMgrClient.h"
#include "WoW/Source/SoundInterface/SoundInterface2.h"
#include "WoW/Source/Ui/OptionCVars.h"
#include "WoW/Source/Ui/Visuals.h"
#include "WoW/Source/WorldClient/DayNight.h"
#include "WoW/Source/WorldClient/DayNight__DNInfo.h"
#include "WoW/Source/WorldClient/LivingWind.h"
#include "WoW/Source/WorldClient/Map.h"
#include "WoW/Source/WorldClient/MapWeather.h"
#include "WoW/Source/WorldClient/World.h"

namespace {
    using namespace Storms;

    constexpr int32_t kThunderNear = 12321;     // Goblin_Weather_Machine_Lightning
    constexpr int32_t kThunderFar = 13006;      // Shaman_Thunder
    constexpr int32_t kGaleLoop = 7695;         // TornadoLoop
    constexpr int32_t kHailLoop = 8535;         // the heaviest rain; played fast it rattles
    constexpr double kTestStart = 1500.0;       // yards upwind
    constexpr float kTestSpeed = 12.0f;

    struct Clap { double at; float distance; };     // when it is heard

    CVar* s_enabled = nullptr;
    CVar* s_amount = nullptr;
    CVar* s_flash = nullptr;
    CVar* s_thunder = nullptr;
    CVar* s_distant = nullptr;
    CVar* s_hail = nullptr;
    CVar* s_hurricanes = nullptr;
    CVar* s_test = nullptr;
    CVar* s_info = nullptr;
    char s_lastInfo[200] = {};

    StormFronts::View s_view;
    StormFronts::Weather s_here;
    std::vector<Clap> s_claps;
    Storm s_testStorm = {};
    double s_testFrom = 0.0;
    int32_t s_testKind = 0;
    double s_clock = 0.0;               // the server's clock less the steady one's; 0: not told yet
    bool s_fine = false;                // and told to the millisecond
    int64_t s_slot = 0;                 // the last slot of strokes looked at
    double s_climateAt = -1.0e9;
    float s_air = 15.0f, s_humidity = 0.5f;
    bool s_climateKnown = false;
    int32_t s_map = -1;
    int32_t s_kit = -1;
    bool s_server = false;              // the server's weather is not clear
    bool s_driving = false;             // the client's weather is ours
    bool s_flashing = false;

    double Steady() { return std::chrono::duration<double>(std::chrono::steady_clock::now().time_since_epoch()).count(); }

    void Info(const char* value) {
        if (s_info && std::strcmp(s_lastInfo, value)) {
            std::snprintf(s_lastInfo, sizeof s_lastInfo, "%s", value);
            s_info->Set(s_lastInfo, true, false, false, false);
        }
    }

    void Sound(int32_t kit) {
        if (kit == s_kit) return;
        s_kit = kit;
        SI2::SetWeatherKitID(kit);
    }

    // The loops the game has for its three strengths of each, changed with some slack so they do not flap.
    int32_t KitFor(Kind kind, float rain) {
        static constexpr int32_t kFirst[4] = { 0, 8533, 8536, 8556 };
        if (kind == Kind::None) return -1;
        const int32_t first = kFirst[static_cast<uint32_t>(kind)];
        const int32_t was = s_kit >= first && s_kit < first + 3 ? s_kit - first + 1 : 0;
        const auto over = [&](int32_t level, float at) { return rain > at - (was >= level ? 0.03f : 0.0f); };
        const int32_t level = over(3, 0.60f) ? 3 : over(2, 0.30f) ? 2 : over(1, 0.05f) ? 1 : 0;
        return level ? first + level - 1 : -1;
    }

    // A loop of its own beside the game's one for the weather, as loud as it is asked to be.
    struct Loop {
        int32_t kit;
        float pitch;
        SE2SoundKitObject object;
        bool on = false;
        double tried = -1.0e9;

        void Play(float volume) {
            if (volume < 0.02f) {
                if (on) SI2::StopSound(&object, 0, 1.0f, 1);
                on = false;
                return;
            }
            const double now = Steady();
            if ((!on || !SI2::IsPlaying(&object)) && now - tried > 2.0) {
                tried = now;
                SE2SoundKitProperties properties;
                properties.ResetToDefaults();
                properties.m_group = 2;         // ambience
                properties.m_loopMode = 1;
                properties.m_volume = volume;
                on = !SI2::PlaySoundKit(kit, nullptr, &object, &properties, 0, nullptr, 0, 0);
                if (on) SI2::SetPitch(&object, pitch);
            }
            if (on) SI2::SetVolume(&object, std::min(volume, 1.0f));
        }
    };

    void Loops(const float* player) {
        static Loop s_wind{ kGaleLoop, 0.75f }, s_rattle{ kHailLoop, 1.6f };
        const float open = player ? 0.45f + 0.55f * std::fabs(LivingWind::RoofOpenness(player)) : 0.0f;      // -1 is not known yet
        s_wind.Play(0.75f * open * Smooth(0.25f, 0.95f, s_here.gale));
        s_rattle.Play(0.80f * open * s_here.hail);
    }

    void Release() {
        s_here = {};
        LivingWind::StormWind(0.0f, 0.0f);
        Loops(nullptr);
        if (s_flashing) DayNight::SetFlashColor(CImVector(), 0.0f);
        s_flashing = false;
        s_view.storms.clear();
        s_view.bolts.clear();
        s_claps.clear();
        if (s_driving && !s_server) {
            World::s_weather->SetType(0, 0.0f, nullptr, true, 1.0f);
            Sound(-1);
        }
        s_driving = false;
        s_kit = -1;
    }

    // stormTest: a storm of the kind asked for sets out upwind and comes straight over.
    void Test(double now, const float player[3], float heading) {
        const int32_t kind = OptionCVars::Int(s_test, 0, 6, 0);
        if (kind != s_testKind) {
            s_testKind = kind;
            s_testFrom = now;
            const float peak[7] = { 0.0f, 0.30f, 0.62f, 1.0f, 1.0f, 1.0f, 1.0f };
            const bool great = kind == 6;       // a small one, and quick, not to wait an hour for its eye
            s_testStorm = {};
            s_testStorm.radius = great ? 1500.0f : 800.0f;
            s_testStorm.eye = great ? 220.0f : 0.0f;
            s_testStorm.hail = kind == 4 ? 1.0f : 0.0f;
            s_testStorm.peak = peak[kind];
            s_testStorm.life = 1.0f;
            s_testStorm.thunder = kind == 3 || kind == 4 ? 1.0f : great ? 0.35f : 0.0f;
            s_testStorm.vx = std::cos(heading) * kTestSpeed * (great ? 2.0f : 1.0f);
            s_testStorm.vy = std::sin(heading) * kTestSpeed * (great ? 2.0f : 1.0f);
            s_testStorm.x = player[0] - std::cos(heading) * kTestStart * (great ? 1.3f : 1.0f);
            s_testStorm.y = player[1] - std::sin(heading) * kTestStart * (great ? 1.3f : 1.0f);
            s_testStorm.key = static_cast<int64_t>(now);
        }
        if (!s_testKind) return;
        Storm storm = s_testStorm;
        storm.x += storm.vx * (now - s_testFrom);
        storm.y += storm.vy * (now - s_testFrom);
        s_view.storms.push_back(storm);
    }

    // The strokes that began since the last frame, how bright the sky is with those alight, and the thunder on its way.
    void Lightning(double now, const float player[3]) {
        const int64_t slot = static_cast<int64_t>(std::floor(now / kStrikeSlot));
        if (slot != s_slot && (s_slot > slot || slot - s_slot > 2)) s_slot = slot - 1;      // a hitch, a new clock
        // A stroke may begin half a slot in: each is taken up when its slot begins and waits for its moment.
        for (; s_slot < slot; ++s_slot) {
            for (const Storm& storm : s_view.storms) {
                Strike strike;
                if (!StrikeIn(storm, now, s_slot + 1, strike)) continue;
                s_view.bolts.push_back({ strike, 0.0f });
                const float distance = static_cast<float>(std::hypot(strike.x - player[0], strike.y - player[1]));
                if (distance < kHeard) s_claps.push_back({ strike.at + distance / kSound, distance });
            }
        }
        float sky = 0.0f;
        for (size_t n = 0; n < s_view.bolts.size();) {
            StormFronts::Bolt& bolt = s_view.bolts[n];
            const double age = now - bolt.strike.at;
            if (age >= kStrikeSeconds || age < -2.0 * kStrikeSlot) {
                bolt = s_view.bolts.back();
                s_view.bolts.pop_back();
                continue;
            }
            bolt.light = StrikeLight(bolt.strike.seed, age);
            const float distance = static_cast<float>(std::hypot(bolt.strike.x - player[0], bolt.strike.y - player[1]));
            sky = std::max(sky, bolt.light * std::exp(-distance / 900.0f));
            ++n;
        }
        // The land and the sky, as spells light them up (SpellVisuals.cpp).
        const float flash = 0.55f * sky * OptionCVars::Float(s_flash, 0.0f, 1.0f, 1.0f);
        if (flash > 0.004f || s_flashing) {
            CImVector colour;
            colour.Set(1.0f, 0.80f, 0.86f, 1.0f);
            s_flashing = flash > 0.004f;
            DayNight::SetFlashColor(colour, s_flashing ? flash : 0.0f);
        }

        static SE2SoundKitObject s_voices[4];
        static uint32_t s_voice = 0;
        const float loud = OptionCVars::Float(s_thunder, 0.0f, 1.0f, 1.0f);
        for (size_t n = 0; n < s_claps.size();) {
            if (s_claps[n].at > now) {
                ++n;
                continue;
            }
            const float distance = s_claps[n].distance;
            const bool late = now - s_claps[n].at > 1.0;
            s_claps[n] = s_claps.back();
            s_claps.pop_back();
            if (late || loud <= 0.0f) continue;
            const bool close = distance < 350.0f;
            SE2SoundKitProperties properties;
            properties.ResetToDefaults();
            properties.m_noRandomStart = 1;
            properties.m_loopMode = 2;
            properties.m_volume = loud * (close ? 1.0f : 0.85f * (1.0f - Smooth(200.0f, kHeard, distance)) + 0.05f);
            SE2SoundKitObject& voice = s_voices[s_voice++ % 4];
            if (!SI2::PlaySoundKit(close ? kThunderNear : kThunderFar, nullptr, &voice, &properties, 0, nullptr, 0, 0)) {
                // The further off, the lower: the air keeps the rumble and loses the crack.
                SI2::SetPitch(&voice, 1.0f - 0.35f * Smooth(200.0f, kHeard, distance));
            }
        }
    }

    const char* Compass(double dx, double dy) {
        static constexpr const char* kNames[8] = { "north", "north-west", "west", "south-west", "south", "south-east", "east", "north-east" };
        const double turn = std::atan2(dy, dx) / (2.0 * kPi);       // +x north, +y west
        return kNames[static_cast<int32_t>(std::floor(turn * 8.0 + 0.5) + 8.0) % 8];
    }

    void Status(const float player[3], const Local& here, float rain) {
        const Storm* nearest = nullptr;
        double best = 1.0e9;
        for (const Storm& storm : s_view.storms) {
            const double edge = std::hypot(storm.x - player[0], storm.y - player[1]) - storm.radius;
            if (edge < best) {
                best = edge;
                nearest = &storm;
            }
        }
        static constexpr const char* kFalls[4] = { "nothing", "rain", "snow", "dust" };
        char text[sizeof s_lastInfo];
        int length = std::snprintf(text, sizeof text, "here: clouds %d%%, %s %d%%", static_cast<int>(here.gloom * 100.0f + 0.5f), kFalls[static_cast<uint32_t>(s_view.kind)], static_cast<int>(rain * 100.0f + 0.5f));
        if (s_here.hail > 0.05f || s_here.gale > 0.25f) length += std::snprintf(text + length, sizeof text - length, ", %s", s_here.hail > 0.05f ? "hail" : s_view.kind == Kind::Snow ? "blizzard" : "gale");
        if (nearest) {
            const char* kind = nearest->eye > 0.0f ? "hurricane" : nearest->hail > 0.0f ? "thunderstorm with hail" : nearest->thunder > 0.0f ? "thunderstorm" : nearest->peak < 0.4f ? "drizzle" : "rain";
            const double dx = nearest->x - player[0], dy = nearest->y - player[1];
            if (best > 0.0) std::snprintf(text + length, sizeof text - length, "; nearest: %s, %d yards to the %s, moving %s", kind, static_cast<int>(best / 50.0 + 0.5) * 50, Compass(dx, dy), Compass(nearest->vx, nearest->vy));
            else std::snprintf(text + length, sizeof text - length, "; inside a storm (%s), moving %s", kind, Compass(nearest->vx, nearest->vy));
        } else {
            std::snprintf(text + length, sizeof text - length, "; no storm within %d yards", static_cast<int>(StormFronts::kSeen));
        }
        Info(text);
    }
}

void StormFronts::RegisterCVars() {
    if (s_enabled) return;
    s_enabled = OptionCVars::Register("rollingStorms", "Rolling storms: rain and thunderstorms that drift over the land (Lumenveil and Azeroth Remastered)", "1");
    s_amount = OptionCVars::Register("stormAmount", "Rolling storms: how many there are, 0.25 to 1.6", "1");
    s_flash = OptionCVars::Register("stormFlash", "Rolling storms: how bright lightning lights the land, 0 to 1", "1");
    s_thunder = OptionCVars::Register("stormThunder", "Rolling storms: how loud the thunder is, 0 to 1", "1");
    s_distant = OptionCVars::Register("stormDistant", "Rolling storms: draw the far ones and the bolts (Vulkan)", "1");
    s_hail = OptionCVars::Register("stormHail", "Rolling storms: some thunderstorms bring hail", "1");
    s_hurricanes = OptionCVars::Register("stormHurricanes", "Rolling storms: now and then a hurricane", "1");
    s_test = CVar::Register("stormTest", "Rolling storms: 1 drizzle, 2 rain, 3 thunderstorm, 4 hail, 5 blizzard, 6 hurricane comes over you now, 0 ends it", 0, "0", nullptr, CATEGORY_GRAPHICS, false, nullptr, false);
    s_info = CVar::Register("stormInfo", "Rolling storms: status", 0, "off", nullptr, CATEGORY_GRAPHICS, false, nullptr, false);
}

double StormFronts::Clock() {
    if (s_clock == 0.0) return std::chrono::duration<double>(std::chrono::system_clock::now().time_since_epoch()).count();
    return Steady() + s_clock;
}

// One that is not the original game's own and has a painted sky all round is taken to be under ground or out of this
// world (Deepholm and the like).
bool StormFronts::OpenAir(int32_t map) {
    const MapRec* rec = g_mapDB.GetRecord(map);
    if (!rec || rec->m_instanceType != 0) return false;
    if (map == 0 || map == 1 || map == 530 || map == 571) return true;
    const DayNight::DNInfo& info = DayNight::g_dnInfo;
    return !(info.m_skybox && info.m_skyboxWeight > 0.5f);
}

const StormFronts::Weather& StormFronts::Here() { return s_here; }

void StormFronts::ServerTime(uint32_t unixSeconds) {
    const double clock = static_cast<double>(unixSeconds) - Steady();
    if (unixSeconds && std::fabs(clock - s_clock) > 2.0) s_clock = clock;      // within that it may be the finer one below
}

// A packet can only be late, so the one that puts the clock furthest ahead is nearest the truth. It gives way a little
// each time, as the two clocks may drift apart.
void StormFronts::ServerTimeMs(uint64_t unixMs) {
    const double clock = static_cast<double>(unixMs) * 0.001 - Steady(), kept = s_clock - 0.002;
    s_clock = s_fine && std::fabs(clock - kept) < 2.0 ? std::max(clock, kept) : clock;
    s_fine = true;
}

bool StormFronts::ServerWeather(uint32_t type, float intensity) {
    s_server = type != 0 && intensity > 0.25f;
    if (s_server) {
        s_kit = -1;         // the caller sets its own sound
        s_driving = false;
        return true;
    }
    return !s_driving;
}

void StormFronts::WorldLeft() {
    s_server = false;
    s_driving = false;
    s_kit = -1;
}

const StormFronts::View* StormFronts::Current() {
    return OptionCVars::Bool(s_distant, false) && !s_view.storms.empty() ? &s_view : nullptr;
}

void StormFronts::Update(float elapsedSec) {
    if (!World::s_weather) return;
    float player[3];
    const bool on = OptionCVars::Bool(s_enabled, false) && Visuals::Current() != Visuals::Stock;
    if (!on || !LivingWind::PlayerPosition(player)) {
        Release();
        Info(on ? "not in the world" : "off");
        return;
    }
    const int32_t map = static_cast<int32_t>(ClntObjMgrGetMapID());
    if (map != s_map) {
        s_map = map;
        s_climateKnown = false;
        s_climateAt = -1.0e9;
        s_view.ground = player[2];
        s_claps.clear();
        s_view.bolts.clear();
        s_testKind = 0;
        if (s_test->m_intValue) s_test->Set("0", true, false, false, false);
    }
    if (!OpenAir(map)) {
        Release();
        Info("no weather on this map");
        return;
    }

    const double now = Clock();
    const float step = std::clamp(elapsedSec, 0.0f, 0.25f);
    const float heading = LivingWind::PrevailingHeading(map);
    s_view.seconds = now;
    Collect(map, heading, OptionCVars::Float(s_amount, 0.25f, 1.6f, 1.0f), now, player[0], player[1], kSeen, s_view.storms);
    if (!OptionCVars::Bool(s_hurricanes, false)) s_view.storms.erase(std::remove_if(s_view.storms.begin(), s_view.storms.end(), [](const Storm& storm) { return storm.eye > 0.0f; }), s_view.storms.end());
    Test(now, player, heading);

    // The air here, twice a second; it is a few dozen look-ups. Eased, so a zone's border does not cut the rain off.
    if (now - s_climateAt > 0.5 || now < s_climateAt) {
        float air = 0.0f, humidity = 0.0f;
        uint32_t zone = 0;
        if (LivingWind::Climate(air, humidity, zone)) {
            const float own = ZoneHumidity(zone);
            if (own >= 0.0f) humidity = own;
            const float ease = s_climateKnown ? 0.08f : 1.0f;
            s_air += (air - s_air) * ease;
            s_humidity += (humidity - s_humidity) * ease;
            s_climateKnown = true;
        }
        s_climateAt = now;
        float ground = 0.0f;
        const C3Vector place(player[0], player[1], player[2] + 1.0f);
        if (!CMap::QueryHeight(place, 1000.0f, &ground)) ground = player[2];
        s_view.ground += (ground - s_view.ground) * 0.03f;
    }

    Local here = At(s_view.storms, now, player[0], player[1]);
    float humidity = s_humidity, air = s_air;
    if (s_testKind) {       // it rains, hails and snows where you ask for it
        humidity = std::max(humidity, 0.5f);
        air = s_testKind == 5 ? -8.0f : std::max(air, 5.0f);
    }
    float worst = 1.0f;
    float rain = here.rain;
    Kind kind = Falls(air, humidity, rain);
    Falls(air, humidity, worst);
    // A change from one to another waits until the old has stopped mattering, as at the freezing point.
    if (kind != s_view.kind && kind != Kind::None && s_view.kind != Kind::None && rain > 0.05f) {
        const float margin = kind == Kind::Snow || s_view.kind == Kind::Snow ? 1.0f : 0.0f;
        if (std::fabs(air - 1.0f) < margin) kind = s_view.kind;
    }
    s_view.kind = kind;
    s_view.yield = worst;

    if (kind == Kind::None) {
        Release();
        Info("no weather in this zone");
        return;
    }
    here.rain = rain;
    Season(kind, air, here);
    Lightning(now, player);
    if (s_server) {
        s_here = {};
        LivingWind::StormWind(0.0f, 0.0f);
        Loops(nullptr);
        Info("the server's own weather is on here");
        return;
    }
    // Snow's gale has no way of its own: the wind's.
    float great = 0.0f;     // Aetheria: inside a hurricane the sea runs higher than under any other storm (SeaSwell.h)
    for (const Storm& storm : s_view.storms) {
        if (storm.eye <= 0.0f) continue;
        const float out = static_cast<float>(std::hypot(storm.x - player[0], storm.y - player[1])) / storm.radius;
        great = std::max(great, storm.life * (1.0f - Smooth(0.5f, 1.0f, out)));
    }
    s_here = { kind, rain, OptionCVars::Bool(s_hail, false) ? here.hail : 0.0f, here.gale, great };
    LivingWind::StormWind(here.gale, kind == Kind::Rain ? here.heading : heading);
    Loops(player);
    const float intensity = Intensity(here);
    if (intensity > 0.004f) {
        World::s_weather->Drive(static_cast<uint32_t>(kind), intensity, step);
        s_driving = true;
    } else if (s_driving) {
        World::s_weather->Drive(0, 0.0f, step);
        s_driving = World::s_weather->GetType() != 0;
    }
    if (s_driving) Sound(KitFor(kind, rain));
    Status(player, here, rain);
}
