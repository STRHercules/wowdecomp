#pragma once

// Aetheria: one swell field for the open sea, drawn only. The water's vertex shader lifts the surface by it (HdWater.cpp,
// HdWaterShaders.h) and the ships ride it (ShipSwell.h), so both move together. Positions, collision, swimming and the
// server stay at sea level.
// Azeroth Remastered visuals with hdWater 1, and Lumenveil (a moving copy of Blizzard's sea, relit by Lumenveil's water).
//   seaSwell        1 = the water surface moves (default 1)
//   shipSwell       1 = ships move (default 1)
// Everything else is the server's: its clock, its size, its roller and its weather (.waves, mod-seamless-ocean), and the
// strength of the sea is kept on a grid that lies still in the world. So it depends on the place and the time alone,
// never on who looks, and all players see the same waves and the same ships on them.
// Each player's swell is full within kFadeStart yards and gone past kFadeEnd. It is still wherever land is near, so
// harbours, rivers and lakes stay as they are.

#include <algorithm>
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
#include "WoW/Source/DB/Rec/MapRec.h"
#include "WoW/Source/ObjectMgrClient/ObjectMgrClient.h"
#include "WoW/Source/Ui/Visuals.h"
#include "WoW/Source/WorldClient/FrameTime.h"
#include "WoW/Source/WorldClient/HD/HdWater.h"
#include "WoW/Source/WorldClient/LivingWind.h"
#include "WoW/Source/WorldClient/Map.h"
#include "WoW/Source/WorldClient/OceanAtlas.h"
#include "WoW/Source/WorldClient/StormFronts.h"
#include "WoW/Source/WorldClient/World.h"

namespace SeaSwell {

constexpr float kFadeStart = 250.0f, kFadeEnd = 400.0f;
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
// The grid of the sea's strength around the player, past kFadeEnd on every side. Four nodes to a tile, so that they
// are the same places on both sides of a map crossing.
constexpr int kNodes = 9, kTileNodes = 4;
constexpr float kSpacing = static_cast<float>(kTile / kTileNodes);
constexpr float kDeep = 40.0f; // yards: deeper than any wave reaches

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

// What the server says the sea is like (.waves); this until it has.
enum class Weather : uint8_t { Auto, Calm, Rough, Storm, Hurricane };
struct Settings {
    float size = 1.0f, roller = 1.0f;
    Weather weather = Weather::Auto;
};

struct Node {
    float depth = 0.0f;                 // yards of water over the highest ground near it, up to kDeep
    float storm = 0.0f, great = 0.0f;   // 0..1 how much a storm has whipped the sea up, how much of that is a hurricane's
};

struct State {
    CVar* ships = nullptr;
    CVar* water = nullptr;
    Settings server;
    float roll = 0.0f, rollPhase = 0.0f; // yards of roller where the strength is 1 (before the crest shape), its phase
    uint32_t frameMs = 0, weatherMs = 0;
    bool seen = false;
    int firstX = 0, firstY = 0;         // the grid's first node in the shared world, in kSpacing
    float gridX = 0.0f, gridY = 0.0f;   // where that is on this map
    int probe = 0;                      // the node to look for land around next
    Node want[kNodes * kNodes], node[kNodes * kNodes];
    float strength[kNodes * kNodes] = {};   // multiplies kHeight at each node this frame
    float size = 0.0f;      // the largest of them
    float scale = 1.0f;     // the server's size, eased
    double atX = 0.0, atY = 0.0; // the player in the shared world, to tell a teleport from a map crossing
    float alongPhase = 0.0f;
    int farFrames = 0;            // frames the player has seemed far from where they were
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
    s.ships = CVar::Register("shipSwell", "Aetheria: 1 = ships move with the open sea (drawn only)", 0, "1", nullptr, CATEGORY_GRAPHICS, false, nullptr, false);
    s.water = CVar::Register("seaSwell", "Aetheria: 1 = the open sea's surface rises and falls (drawn only)", 0, "1", nullptr, CATEGORY_GRAPHICS, false, nullptr, false);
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

// How deep the sea is at (x, y), yards. 0 on land, in lakes and rivers, and where the map is not loaded.
inline float Depth(float x, float y) {
    C3Vector probe(x, y, -3.0f);
    int32_t type = 0;
    float level = 0.0f, ground = 0.0f;
    CMapChunk* chunk = nullptr;
    if (!CMap::QueryLiquidTerrain(&probe, &type, &level, 0) || std::fabs(level) > 4.0f)
        return 0.0f;
    const LiquidTypeRec* rec = g_liquidTypeDB.GetRecord(type);
    if (!rec || rec->m_soundBank != 1 || !CMap::LinkStaticEntityGetChunk(probe, &ground, &chunk))
        return 0.0f;
    return Clamp(level - ground, 0.0f, kDeep);
}

// The shallowest place within a node of (x, y). The waves there are kept low enough never to bare the seabed.
inline float Shallowest(float x, float y) {
    float depth = kDeep;
    for (int i = -4; i <= 4; ++i)
        for (int j = -4; j <= 4 && depth > 0.0f; ++j)
            depth = std::min(depth, Depth(x + i * kSpacing / 4.0f, y + j * kSpacing / 4.0f));
    return depth;
}

inline float Ease(float from, float to, float step) { return from + Clamp(to - from, -step, step); }

inline void Probe(State& s, int n) {
    s.want[n].depth = Shallowest(s.gridX + (n / kNodes) * kSpacing, s.gridY + (n % kNodes) * kSpacing);
}

// The storms over each node (their rain, or their wind where the rain is light). A drizzle does nothing. They come from
// Storms.h as they are for everyone: not what this player's weather sliders or stormTest make of them.
inline void Storms(State& s, double t) {
    static std::vector<::Storms::Storm> s_storms;
    s_storms.clear();
    const int map = static_cast<int>(ClntObjMgrGetMapID());
    const MapRec* rec = g_mapDB.GetRecord(map);
    if (s.server.weather == Weather::Auto && rec && rec->m_instanceType == 0)
        ::Storms::Collect(map, LivingWind::PrevailingHeading(map), 1.0f, t, s.x, s.y, 2200.0, s_storms);
    for (int n = 0; n < kNodes * kNodes; ++n) {
        const double x = s.gridX + (n / kNodes) * kSpacing, y = s.gridY + (n % kNodes) * kSpacing;
        const ::Storms::Local here = ::Storms::At(s_storms, t, x, y);
        const float rain = Clamp((::Storms::Intensity(here) - 0.35f) / 0.5f, 0.0f, 1.0f);
        const float gale = Clamp((here.gale - 0.1f) / 0.6f, 0.0f, 1.0f);
        float great = s.server.weather == Weather::Hurricane ? 1.0f : 0.0f;
        for (const ::Storms::Storm& storm : s_storms)
            if (storm.eye > 0.0f)
                great = std::max(great, storm.life * (1.0f - ::Storms::Smooth(0.5f, 1.0f,
                    static_cast<float>(std::hypot(storm.x - x, storm.y - y)) / storm.radius)));
        s.want[n].storm = s.server.weather >= Weather::Storm ? 1.0f : std::max(rain, gale);
        s.want[n].great = great;
    }
}

// Lays the grid around the player. What is already known moves along with it.
inline void MoveGrid(State& s, double ox, double oy, bool jumped) {
    const int x = static_cast<int>(std::lround((s.x - ox) / kSpacing)) - kNodes / 2;
    const int y = static_cast<int>(std::lround((s.y - oy) / kSpacing)) - kNodes / 2;
    const int dx = static_cast<int>(std::remainder(static_cast<double>(x - s.firstX), kWorldX / kSpacing));
    const int dy = static_cast<int>(std::remainder(static_cast<double>(y - s.firstY), kWorldY / kSpacing));
    s.firstX = x;
    s.firstY = y;
    s.gridX = static_cast<float>(ox + x * static_cast<double>(kSpacing));
    s.gridY = static_cast<float>(oy + y * static_cast<double>(kSpacing));
    if (!jumped && !dx && !dy)
        return;
    Node want[kNodes * kNodes], node[kNodes * kNodes];
    std::copy(std::begin(s.want), std::end(s.want), want);
    std::copy(std::begin(s.node), std::end(s.node), node);
    bool fresh[kNodes * kNodes];
    for (int n = 0; n < kNodes * kNodes; ++n) {
        const int i = n / kNodes + dx, j = n % kNodes + dy;
        fresh[n] = jumped || i < 0 || i >= kNodes || j < 0 || j >= kNodes;
        if (fresh[n]) {
            Probe(s, n);
        } else {
            s.want[n] = want[i * kNodes + j];
            s.node[n] = node[i * kNodes + j];
        }
    }
    Storms(s, StormFronts::Clock());
    for (int n = 0; n < kNodes * kNodes; ++n)
        if (fresh[n])
            s.node[n] = s.want[n];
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
    jumped = jumped || !s.seen;
    if (jumped)
        dt = 0.0f;
    s.seen = true;
    s.frameMs = now;

    // The server's clock, so that everyone sees the same waves.
    const double t = StormFronts::Clock();
    MoveGrid(s, ox, oy, jumped);
    for (int i = 0; i < 2; ++i) { // the whole grid in under a second: the land may not have been loaded before
        s.probe = (s.probe + 1) % (kNodes * kNodes);
        Probe(s, s.probe);
    }
    if (now - s.weatherMs >= 1000) {
        Storms(s, t);
        s.weatherMs = now;
    }

    // Swells come and go over minutes: light most of the time, a bigger set now and then.
    float set = Clamp((static_cast<float>(std::sin(t * 0.0757) + 0.6 * std::sin(t * 0.0459 + 1.3))) * 1.25f, 0.0f, 1.0f);
    set = s.server.weather == Weather::Auto ? set * set * (3.0f - 2.0f * set) : (s.server.weather == Weather::Calm ? 0.0f : 1.0f);
    s.scale = jumped ? s.server.size : Ease(s.scale, s.server.size, dt * 0.3f);
    // Yards a strength of 1 can take the water down, every swell at its lowest at once.
    const float trough = kHeight[0] + kHeight[1] + kHeight[2] + kRollHeight * s.server.roller * kRollMean;
    s.size = 0.0f;
    for (int n = 0; n < kNodes * kNodes; ++n) {
        Node& at = s.node[n];
        at.depth = Ease(at.depth, s.want[n].depth, dt * 5.0f);
        at.storm = Ease(at.storm, s.want[n].storm, dt * 0.1f);
        at.great = Ease(at.great, s.want[n].great, dt * 0.1f);
        const float weather = (0.45f + 0.55f * std::max(set, at.storm)) * (1.0f + 0.55f * at.storm) *
            (1.0f + kHurricane * at.great); // calm, rough sets, storms, hurricanes
        s.strength[n] = std::min(s.scale * weather, at.depth / trough);
        s.size = std::max(s.size, s.strength[n]);
    }
    for (int i = 0; i < kWaves; ++i)
        s.phase[i] = static_cast<float>(std::fmod(t * kSpeed[i] + kX[i] * ox + kY[i] * oy, 6.283185307179586));
    s.roll = kRollHeight * s.server.roller;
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

// The server's word on the sea, and its clock (SMSG_ESTERIA_SEAMLESS_TRANSFER, mode 3).
inline void FromServer(uint64_t unixMs, float size, float roller, uint8_t weather) {
    StormFronts::ServerTimeMs(unixMs);
    Settings& to = Get().server;
    to.size = Clamp(size, 0.0f, 3.0f);
    to.roller = Clamp(roller, 0.0f, 2.0f);
    to.weather = weather <= static_cast<uint8_t>(Weather::Hurricane) ? static_cast<Weather>(weather) : Weather::Auto;
}

inline float Fade(float x, float y) {
    const State& s = Get();
    const float d = std::sqrt((x - s.x) * (x - s.x) + (y - s.y) * (y - s.y));
    const float u = Clamp((d - kFadeStart) / (kFadeEnd - kFadeStart), 0.0f, 1.0f);
    return 1.0f - u * u * (3.0f - 2.0f * u);
}

// How much of the swell there is at (x, y). The water shaders read the grid the same way.
inline float Strength(float x, float y) {
    const State& s = Get();
    const float gx = Clamp((x - s.gridX) / kSpacing, 0.0f, kNodes - 1.001f), gy = Clamp((y - s.gridY) / kSpacing, 0.0f, kNodes - 1.001f);
    const int i = static_cast<int>(gx), j = static_cast<int>(gy);
    const float u = gx - i, v = gy - j, fx = u * u * (3.0f - 2.0f * u), fy = v * v * (3.0f - 2.0f * v);
    const float* at = &s.strength[i * kNodes + j];
    const float low = at[0] + (at[1] - at[0]) * fy, high = at[kNodes] + (at[kNodes + 1] - at[kNodes]) * fy;
    return (low + (high - low) * fx) * Fade(x, y);
}

// The furthest the water can be drawn from sea level, yards: what is off screen when flat may not be now. In steps of
// 4 so a still view keeps its cached visibility.
inline float Reach() {
    const State& s = Get();
    return s.size > 0.0f && WaterOn() ? 4.0f * std::ceil(s.size * (kHeight[0] + kHeight[1] + kHeight[2] + s.roll) / 4.0f) : 0.0f;
}

// Height of the swell above sea level at (x, y), yards. The water shader computes the same sum.
inline float Height(float x, float y) {
    const State& s = Get();
    const float strength = Strength(x, y);
    if (strength <= 0.0f)
        return 0.0f;
    float h = 0.0f;
    for (int i = 0; i < kWaves; ++i)
        h += kHeight[i] * std::sin(kX[i] * x + kY[i] * y - s.phase[i]);
    float crest = 0.5f + 0.5f * std::sin(kRollX * x + kRollY * y - s.rollPhase);
    crest *= crest;
    crest *= crest;
    const float along = 0.65f + 0.35f * std::sin(kAlongY * y - kAlongX * x + s.alongPhase);
    return (h + s.roll * (crest * along - kRollMean)) * strength;
}

} // namespace SeaSwell
