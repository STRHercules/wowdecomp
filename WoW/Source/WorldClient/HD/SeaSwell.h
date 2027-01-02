#pragma once

// Aetheria: one swell field for the open sea, drawn only. The water's vertex shader lifts the surface by it (HdWater.cpp,
// HdWaterShaders.h) and the ships ride it (ShipSwell.h), so both move together. Positions, collision, swimming and the
// server stay at sea level.
// Azeroth Remastered visuals with hdWater 1, and Lumenveil (a moving copy of Blizzard's sea, relit by Lumenveil's water).
//   seaSwell        1 = the water surface moves (default 0)
//   shipSwell       1 = ships move (default 0)
//   shipSwellScale  swell size for both, 0 to 3 (default 1)
// The swell is full within kFadeStart yards of the player and gone past kFadeEnd, and only while the player is in open
// sea (ocean all round), so coasts, harbours, rivers and lakes stay still.

#include <cmath>
#include <cstdint>
#include <unordered_map>
#include "Engine/Source/Tempest/C44Matrix.h"
#include "Engine/Source/ConsoleBase/ConsoleVar.h"
#include "Engine/Source/ConsoleBase/Types.h"
#include "WoW/Source/WorldClient/DayNight.h"
#include "WoW/Source/WorldClient/DayNight__DNInfo.h"
#include "WoW/Source/DB/DBClient/DBClient.h"
#include "WoW/Source/DB/Rec/LiquidTypeRec.h"
#include "WoW/Source/ObjectMgrClient/ObjectMgrClient.h"
#include "WoW/Source/Ui/Visuals.h"
#include "WoW/Source/WorldClient/FrameTime.h"
#include "WoW/Source/WorldClient/HD/HdWater.h"
#include "WoW/Source/WorldClient/LivingWind.h"
#include "WoW/Source/WorldClient/MapWeather.h"
#include "WoW/Source/WorldClient/OceanAtlas.h"
#include "WoW/Source/WorldClient/StormFronts.h"
#include "WoW/Source/WorldClient/World.h"

namespace SeaSwell {

constexpr float kFadeStart = 120.0f, kFadeEnd = 250.0f;
constexpr int kWaves = 3;
// Travel direction times wave number (radians a yard), height (yards at full strength), radians a second.
// Long swells (150, 85 and 42 yards) so a hull rides them instead of being washed over.
// The wave numbers fit a whole number of times round the sea maps' shared world (OceanAtlas: 151 tiles along x, 168
// along y), so the pattern carries on across every crossing. The water shaders hold the same numbers.
constexpr float kX[kWaves] = { 0.0295695f, 0.0127952f, 0.1430881f };
constexpr float kY[kWaves] = { 0.0295927f, 0.0727896f, -0.0436878f };
constexpr float kHeight[kWaves] = { 1.5f, 0.7f, 0.2f };
constexpr float kSpeed[kWaves] = { 0.67f, 0.89f, 1.27f };
// A hurricane's sea over a thunderstorm's: this much bigger again.
constexpr float kHurricane = 0.5f;
// The roller: one tall wave with a narrow crest and wide trough, 78 yards apart, about 9 yards a second. It is what
// picks a ship up and drops it. Its height varies along the crest so it does not run as one straight wall.
constexpr float kRollX = 0.0565643f, kRollY = 0.0565907f, kAlongX = 0.0199730f, kAlongY = 0.0199856f;
constexpr float kRollHeight = 3.8f, kRollSpeed = 0.75f, kRollMean = 0.18f;

constexpr int kHullStations = 12;
constexpr int kHulls = 8; // the nearest ships get a dry inside and white water
constexpr double kTile = 533.3333333, kWorldX = 151 * kTile, kWorldY = 168 * kTile;

// A hull near the player, so the water is not drawn inside it (HdWaterShaders.h). The longship sits at its own
// waterline and waves climb its sides.
struct HullShape {
    uint64_t guid = 0;
    uint32_t frameMs = 0;
    float away = 0.0f;                  // squared yards from the player
    float place[4] = {};                // xy = the hull, zw = cos and sin of its heading
    float span[4] = {};                 // x = first station (hull x), y = 1 / station spacing, z = centre y, w = 1 = on
    float plane[4] = {};                // drawn height above sea level at the origin, slope along, slope across, half width at the water
    float half[kHullStations] = {};     // half width of the deck at each station, yards
};

struct State {
    CVar* ships = nullptr;
    CVar* water = nullptr;
    CVar* scale = nullptr;
    CVar* roller = nullptr;
    float roll = 0.0f, rollPhase = 0.0f; // yards of roller this frame (before the crest shape), its phase
    uint32_t frameMs = 0, probeMs = 0;
    bool seen = false, openSea = false;
    float sea = 0.0f;       // 0..1, fades with the open sea
    float size = 0.0f;      // multiplies kHeight this frame
    float storm = 0.0f;     // 0..1, how much the weather overhead has whipped the sea up
    float great = 0.0f;     // 0..1, how much of that is a hurricane's
    double atX = 0.0, atY = 0.0; // the player in the shared world, to tell a teleport from a map crossing
    float alongPhase = 0.0f;
    int farFrames = 0;            // frames the player has seemed far from where they were
    float wind = 1.0f;      // the wind's share of the size, eased
    float x = 0.0f, y = 0.0f; // the player
    float phase[kWaves] = {};
    HullShape hulls[kHulls];
};

inline State& Get() {
    static State s;
    return s;
}

inline float Clamp(float v, float lo, float hi) { return v < lo ? lo : (v > hi ? hi : v); }

// How bright unlit white things should be drawn: full by day, dimmer through the night.
inline float Daylight() {
    const float day = DayNight::g_dnInfo.m_dayProgression; // 0..1, midnight to midnight
    return 0.35f + 0.65f * Clamp((0.5f - std::fabs(day - 0.5f) - 0.2f) * 12.0f, 0.0f, 1.0f);
}

inline void Register() {
    State& s = Get();
    if (s.ships)
        return;
    s.ships = CVar::Register("shipSwell", "Aetheria: 1 = ships move with the open sea (drawn only)", 0, "0", nullptr, CATEGORY_GRAPHICS, false, nullptr, false);
    s.water = CVar::Register("seaSwell", "Aetheria: 1 = the open sea's surface rises and falls (drawn only)", 0, "0", nullptr, CATEGORY_GRAPHICS, false, nullptr, false);
    s.scale = CVar::Register("shipSwellScale", "Aetheria: size of the sea swell, ships and water (0 to 3)", 0, "1", nullptr, CATEGORY_GRAPHICS, false, nullptr, false);
    s.roller = CVar::Register("seaRoller", "Aetheria: height of the tall rolling wave, 0 = none to 2", 0, "1", nullptr, CATEGORY_GRAPHICS, false, nullptr, false);
}

// The player asked for waves or for ships that ride them.
inline bool Wanted() {
    Register();
    return (Get().ships && Get().ships->m_intValue != 0) || (Get().water && Get().water->m_intValue != 0);
}

// Only water that HdWater.cpp draws can move: ships would rock over a flat sea.
inline bool Moves() {
    if (Visuals::Current() == Visuals::Lumenveil) return HD::WaterSwellReady();
    static CVar* s_hdWater = nullptr;
    if (!s_hdWater) s_hdWater = CVar::LookupRegistered("hdWater");
    return Visuals::Current() == Visuals::AzerothRemastered && s_hdWater && s_hdWater->m_intValue == 1;
}
inline bool ShipsOn() { Register(); return Get().ships && Get().ships->m_intValue != 0 && Moves(); }
inline bool WaterOn() { Register(); return Get().water && Get().water->m_intValue != 0 && Moves(); }

inline bool OceanAt(float x, float y) {
    C3Vector probe(x, y, -3.0f);
    int32_t type = 0;
    float level = 0.0f;
    if (!World::QueryLiquidStatus(&probe, &type, &level) || std::fabs(level) > 4.0f)
        return false;
    const LiquidTypeRec* rec = g_liquidTypeDB.GetRecord(type);
    return rec && rec->m_soundBank == 1;
}

inline bool OpenSea(float x, float y) {
    if (!OceanAt(x, y))
        return false;
    for (int ring = 1; ring <= 2; ++ring) {
        for (int i = 0; i < 8; ++i) {
            float a = i * 0.7853982f + ring * 0.39f;
            if (!OceanAt(x + std::cos(a) * 70.0f * ring, y + std::sin(a) * 70.0f * ring))
                return false;
        }
    }
    return true;
}

// Once a frame (later calls in the frame do nothing). Main thread.
inline void Update() {
    Register();
    State& s = Get();
    const uint32_t now = FrameTime::s_curTimeMs;
    if (s.seen && s.frameMs == now)
        return;
    float dt = s.seen ? static_cast<int32_t>(now - s.frameMs) * 0.001f : 0.0f;
    bool jumped = false;
    // Where this map sits in the sea maps' shared world: crossing to another sea moves the numbers, not the water.
    const OceanAtlas::Frame* frame = OceanAtlas::Find(static_cast<int>(ClntObjMgrGetMapID()));
    const double ox = frame ? frame->row * kTile : 0.0, oy = frame ? frame->col * kTile : 0.0;
    float at[3];
    if (LivingWind::PlayerPosition(at)) {
        const bool away = std::fabs(std::remainder(at[0] - ox - s.atX, kWorldX)) +
            std::fabs(std::remainder(at[1] - oy - s.atY, kWorldY)) > 200.0;
        // A real teleport stays far; one odd frame during a crossing does not.
        s.farFrames = away ? s.farFrames + 1 : 0;
        jumped = s.farFrames > 2;
        if (!away || jumped || !s.seen) {
            s.x = at[0];
            s.y = at[1];
            s.atX = at[0] - ox;
            s.atY = at[1] - oy;
            s.farFrames = 0;
        }
    }
    if (dt < 0.0f || dt > 0.5f)
        dt = 0.0f; // a hitch or a minimised window: the sea carries on as it was
    if (!s.seen || jumped) {
        s.sea = 0.0f;
        s.storm = 0.0f;
        s.great = 0.0f;
        s.wind = 1.0f;
        s.probeMs = now - 1000;
        dt = 0.0f;
    }
    s.seen = true;
    s.frameMs = now;
    if (now - s.probeMs >= 1000) {
        s.openSea = OpenSea(s.x, s.y);
        s.probeMs = now;
    }
    const float target = s.openSea ? 1.0f : 0.0f;
    s.sea += Clamp(target - s.sea, -dt * 0.2f, dt * 0.2f);

    // Swells come and go over minutes: light most of the time, a bigger set now and then.
    // The server's clock, so that everyone sees the same waves (to about a second).
    const double t = StormFronts::Clock();
    float set = Clamp((static_cast<float>(std::sin(t * 0.0757) + 0.6 * std::sin(t * 0.0459 + 1.3))) * 1.25f, 0.0f, 1.0f);
    set = set * set * (3.0f - 2.0f * set);
    // A storm overhead (its rain, or its wind where the rain is light) keeps the sea rough and makes it bigger. A
    // drizzle does nothing. It builds over about a minute and dies down over about two.
    const float weather = World::s_weather ? World::s_weather->m_intensity : 0.0f;
    const float rain = Clamp((weather - 0.35f) / 0.5f, 0.0f, 1.0f);
    const float gale = Clamp((LivingWind::Gale() - 0.1f) / 0.6f, 0.0f, 1.0f);
    constexpr float kBuild = 1.0f / 60.0f, kEase = 1.0f / 120.0f; // a second, of the whole way
    s.storm += Clamp((rain > gale ? rain : gale) - s.storm, -dt * kEase, dt * kBuild);
    set = set > s.storm ? set : s.storm;
    s.great += Clamp(StormFronts::Here().great - s.great, -dt * kEase, dt * kBuild);
    const float blowing = LivingWind::Active() ? Clamp(0.8f + LivingWind::Strength() * 0.5f, 0.8f, 1.3f) : 1.0f;
    s.wind += Clamp(blowing - s.wind, -dt * 0.01f, dt * 0.015f);
    const float scale = Clamp(s.scale ? s.scale->m_floatValue : 1.0f, 0.0f, 3.0f);
    s.size = s.sea * scale * (0.45f + 0.55f * set) * s.wind * (1.0f + 0.55f * s.storm) *
        (1.0f + kHurricane * s.great); // calm, rough sets, storms, hurricanes
    for (int i = 0; i < kWaves; ++i)
        s.phase[i] = static_cast<float>(std::fmod(t * kSpeed[i] + kX[i] * ox + kY[i] * oy, 6.283185307179586));
    s.roll = s.size * kRollHeight * Clamp(s.roller ? s.roller->m_floatValue : 1.0f, 0.0f, 2.0f);
    s.rollPhase = static_cast<float>(std::fmod(t * kRollSpeed + kRollX * ox + kRollY * oy, 6.283185307179586));
    s.alongPhase = static_cast<float>(std::fmod(kAlongX * ox - kAlongY * oy, 6.283185307179586));
}

// What each unit was last drawn with, so the camera can ride the same deck or wave.
struct Drawn {
    C44Matrix delta;
    uint32_t frameMs;
};

inline std::unordered_map<uint64_t, Drawn>& DrawnUnits() {
    static std::unordered_map<uint64_t, Drawn> s;
    return s;
}

inline void Record(uint64_t guid, const C44Matrix& delta) {
    DrawnUnits()[guid] = { delta, FrameTime::s_curTimeMs };
}

inline bool Find(uint64_t guid, C44Matrix& out) {
    const auto it = DrawnUnits().find(guid);
    if (it == DrawnUnits().end() || FrameTime::s_curTimeMs - it->second.frameMs > 250)
        return false;
    out = it->second.delta;
    return true;
}

inline float Fade(float x, float y) {
    const State& s = Get();
    const float d = std::sqrt((x - s.x) * (x - s.x) + (y - s.y) * (y - s.y));
    const float u = Clamp((d - kFadeStart) / (kFadeEnd - kFadeStart), 0.0f, 1.0f);
    return 1.0f - u * u * (3.0f - 2.0f * u);
}

// The furthest the water can be drawn from sea level, yards: what is off screen when flat may not be now. In steps of
// 4 so a still view keeps its cached visibility.
inline float Reach() {
    const State& s = Get();
    return s.size > 0.0f && WaterOn() ? 4.0f * std::ceil((s.size * (kHeight[0] + kHeight[1] + kHeight[2]) + s.roll) / 4.0f) : 0.0f;
}

// Height of the swell above sea level at (x, y), yards. The water shader computes the same sum.
inline float Height(float x, float y) {
    const State& s = Get();
    float h = 0.0f;
    for (int i = 0; i < kWaves; ++i)
        h += kHeight[i] * std::sin(kX[i] * x + kY[i] * y - s.phase[i]);
    float crest = 0.5f + 0.5f * std::sin(kRollX * x + kRollY * y - s.rollPhase);
    crest *= crest;
    crest *= crest;
    const float along = 0.65f + 0.35f * std::sin(kAlongY * y - kAlongX * x + s.alongPhase);
    return (h * s.size + s.roll * (crest * along - kRollMean)) * Fade(x, y);
}

} // namespace SeaSwell
