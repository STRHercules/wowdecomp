#ifndef WOW_SOURCE_WORLDCLIENT_STORMS_H
#define WOW_SOURCE_WORLDCLIENT_STORMS_H

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <vector>

// Not in the original binary. Where the storms are: pure functions of the map and the server's clock, so every player
// sees the same storm over the same hills without the server knowing of it. No client types: Tools/VulkanTests tests it
// on its own. StormFronts.cpp makes the client's weather of it, HD/HdStorm.cpp draws the far ones and the lightning.
//
// A grid drifts over the map with the prevailing wind. Each of its cells may hold one storm, which grows, wanders with
// the grid and dies, and then another. A much wider grid holds the few hurricanes. World axes: +x north, +y west; angles from +x toward +y.
namespace Storms {

constexpr float kPi = 3.14159265f;
constexpr double kCell = 2600.0;        // yards; no storm but a hurricane reaches further than one from its centre
constexpr double kDrift = 5.0;          // yards a second
constexpr double kPeriod = 2700.0;      // seconds from one storm of a cell to the next
constexpr float kShare = 0.62f;         // of the cells' turns that have a storm
constexpr double kGreatCell = 16000.0;  // the same three for the hurricanes
constexpr double kGreatPeriod = 10800.0;
constexpr float kGreatShare = 0.16f;
constexpr float kReach = 1.7f;          // radii out to where its clouds darken the sky
constexpr double kStrikeSlot = 1.5;     // seconds; each has at most one stroke of lightning in a storm
constexpr double kStrikeSeconds = 0.7;  // a stroke is seen for
constexpr float kSound = 375.0f;        // yards a second
constexpr float kHeard = 2600.0f;       // yards

struct Storm {
    double x, y;            // its centre now
    float vx, vy;           // yards a second
    float radius;           // of the rain, yards
    float peak;             // 0..1 how hard it rains at its worst: under 0.4 drizzle, over 0.75 a thunderstorm
    float life;             // 0..1 grown
    float thunder;          // 0..1
    int64_t key;            // its own number
    float hail = 0.0f;      // 0..1 how much of it there is in its core
    float eye = 0.0f;       // a hurricane's: the radius of the calm in the middle, yards; 0 for all others
};

struct Local {
    float gloom = 0.0f;     // 0..1 how much its clouds close the sky
    float rain = 0.0f;      // 0..1
    float hail = 0.0f;      // 0..1
    float gale = 0.0f;      // 0..1 how much its wind has taken over
    float heading = 0.0f;   // where that blows
};

struct Strike {
    double at;              // when, on the server's clock
    double x, y;
    bool ground;            // a bolt to the ground; else it only lights the cloud
    uint32_t seed;
};

inline float Random(int64_t a, int64_t b, uint32_t salt) {
    uint32_t h = salt * 0xCB1AB31Fu;
    for (const int64_t part : { a, b }) {
        h = (h ^ static_cast<uint32_t>(part)) * 0x7FEB352Du;
        h = (h ^ (h >> 15) ^ static_cast<uint32_t>(part >> 32)) * 0x846CA68Bu;
        h ^= h >> 16;
    }
    return static_cast<float>(h >> 8) / 16777216.0f;
}

inline float Smooth(float low, float high, float x) {
    const float t = std::clamp((x - low) / (high - low), 0.0f, 1.0f);
    return t * t * (3.0f - 2.0f * t);
}

inline float Noise(double x, double y, uint32_t salt) {
    const double fx = std::floor(x), fy = std::floor(y);
    const int64_t ix = static_cast<int64_t>(fx), iy = static_cast<int64_t>(fy);
    const float tx = Smooth(0.0f, 1.0f, static_cast<float>(x - fx)), ty = Smooth(0.0f, 1.0f, static_cast<float>(y - fy));
    const float low = Random(ix, iy, salt) * (1.0f - tx) + Random(ix + 1, iy, salt) * tx;
    const float high = Random(ix, iy + 1, salt) * (1.0f - tx) + Random(ix + 1, iy + 1, salt) * tx;
    return low * (1.0f - ty) + high * ty;
}

// The storms whose centres are within `reach` of a place. heading: where the prevailing wind blows, radians. amount: how
// many there are (1); with more, the ones there were stay.
inline void Collect(int32_t map, float heading, float amount, double seconds, double x, double y, double reach, std::vector<Storm>& out) {
    out.clear();
    const double vx = std::cos(heading) * kDrift, vy = std::sin(heading) * kDrift;
    const double fx = x - vx * seconds, fy = y - vy * seconds;      // in the drifting grid
    const int64_t x0 = static_cast<int64_t>(std::floor((fx - reach) / kCell)), x1 = static_cast<int64_t>(std::floor((fx + reach) / kCell));
    const int64_t y0 = static_cast<int64_t>(std::floor((fy - reach) / kCell)), y1 = static_cast<int64_t>(std::floor((fy + reach) / kCell));
    for (int64_t cy = y0; cy <= y1; ++cy) {
        for (int64_t cx = x0; cx <= x1; ++cx) {
            const uint32_t salt = 1000u * static_cast<uint32_t>(map + 1);
            const double beat = seconds / kPeriod + Random(cx, cy, salt);
            const int64_t turn = static_cast<int64_t>(std::floor(beat));
            const float age = static_cast<float>(beat - std::floor(beat));
            const int64_t key = static_cast<int64_t>(Random(cx, cy, salt + 1) * 16777216.0f) << 32 | static_cast<int64_t>(Random(turn, cx - cy, salt + 2) * 16777216.0f);
            if (Random(key, turn, 1) >= kShare * amount) continue;
            Storm storm;
            storm.key = key;
            storm.x = (static_cast<double>(cx) + Random(key, turn, 2)) * kCell + vx * seconds;
            storm.y = (static_cast<double>(cy) + Random(key, turn, 3)) * kCell + vy * seconds;
            if ((storm.x - x) * (storm.x - x) + (storm.y - y) * (storm.y - y) > reach * reach) continue;
            storm.vx = static_cast<float>(vx);
            storm.vy = static_cast<float>(vy);
            const float kind = Random(key, turn, 4), much = Random(key, turn, 5), wide = Random(key, turn, 6);
            if (kind < 0.40f) {             // drizzle
                storm.peak = 0.14f + 0.20f * much;
                storm.radius = 900.0f + 500.0f * wide;
            } else if (kind < 0.72f) {      // rain
                storm.peak = 0.42f + 0.28f * much;
                storm.radius = 750.0f + 450.0f * wide;
            } else {                        // a thunderstorm
                storm.peak = 0.78f + 0.22f * much;
                storm.radius = 700.0f + 450.0f * wide;
            }
            storm.life = Smooth(0.0f, 0.22f, age) * (1.0f - Smooth(0.78f, 1.0f, age));
            storm.thunder = Smooth(0.70f, 0.95f, storm.peak * storm.life);
            if (kind >= 0.72f && Random(key, turn, 7) < 0.40f) storm.hail = 0.55f + 0.45f * Random(key, turn, 8);
            if (storm.life > 0.0f) out.push_back(storm);
        }
    }
    // The hurricanes: seen from their edge, not their centre.
    const double wide = reach + 3400.0 * kReach;
    for (int64_t cy = static_cast<int64_t>(std::floor((fy - wide) / kGreatCell)); cy <= static_cast<int64_t>(std::floor((fy + wide) / kGreatCell)); ++cy) {
        for (int64_t cx = static_cast<int64_t>(std::floor((fx - wide) / kGreatCell)); cx <= static_cast<int64_t>(std::floor((fx + wide) / kGreatCell)); ++cx) {
            const uint32_t salt = 1000u * static_cast<uint32_t>(map + 1) + 500u;
            const double beat = seconds / kGreatPeriod + Random(cx, cy, salt);
            const int64_t turn = static_cast<int64_t>(std::floor(beat));
            const float age = static_cast<float>(beat - std::floor(beat));
            const int64_t key = static_cast<int64_t>(Random(cx, cy, salt + 1) * 16777216.0f) << 32 | static_cast<int64_t>(Random(turn, cx - cy, salt + 2) * 16777216.0f);
            if (Random(key, turn, 1) >= kGreatShare * amount) continue;
            Storm storm;
            storm.key = key;
            storm.x = (static_cast<double>(cx) + Random(key, turn, 2)) * kGreatCell + vx * seconds;
            storm.y = (static_cast<double>(cy) + Random(key, turn, 3)) * kGreatCell + vy * seconds;
            storm.radius = 2600.0f + 800.0f * Random(key, turn, 6);
            const double away = reach + storm.radius * kReach;
            if ((storm.x - x) * (storm.x - x) + (storm.y - y) * (storm.y - y) > away * away) continue;
            storm.vx = static_cast<float>(vx);
            storm.vy = static_cast<float>(vy);
            storm.eye = 240.0f + 120.0f * Random(key, turn, 5);
            storm.life = Smooth(0.0f, 0.15f, age) * (1.0f - Smooth(0.85f, 1.0f, age));
            storm.peak = 1.0f;
            storm.thunder = 0.35f * storm.life;
            if (storm.life > 0.0f) out.push_back(storm);
        }
    }
}

// Inside a hurricane: arms of rain that turn about the eye, the worst of it around that, and nothing in it. The wind
// circles it, a little inwards, and as a hurricane here is wide its wind is felt before its rain.
inline Local InHurricane(const Storm& storm, double seconds, double dx, double dy) {
    Local local;
    const float away = static_cast<float>(std::sqrt(dx * dx + dy * dy)), out = away / storm.radius, around = static_cast<float>(std::atan2(dy, dx));
    const float wall = Smooth(0.75f, 1.30f, away / storm.eye);
    const float arm = 0.5f + 0.5f * std::sin(2.0f * around + 5.0f * std::log(std::max(out, 0.05f)) - static_cast<float>(std::fmod(seconds * 0.012, 2.0 * kPi)));
    const float solid = 1.0f - Smooth(0.18f, 0.40f, out);           // around the eye the arms are one
    local.rain = storm.life * wall * (1.0f - Smooth(0.55f, 1.0f, out)) * (0.35f + 0.65f * std::max(solid, Smooth(0.25f, 0.75f, arm)));
    local.gale = storm.life * (0.06f + 0.94f * wall) * (1.0f - Smooth(0.25f, 1.20f, out));
    local.gloom = storm.life * (0.30f + 0.70f * wall) * (1.0f - Smooth(1.0f, kReach * 0.85f, out));
    local.heading = around + 0.5f * kPi + 0.35f;
    return local;
}

// What the storms make of a place: ragged edges, and showers within them that come and go.
inline Local At(const std::vector<Storm>& storms, double seconds, double x, double y) {
    Local local;
    for (const Storm& storm : storms) {
        const double dx = x - storm.x, dy = y - storm.y;       // the raggedness goes with the storm
        if (storm.eye > 0.0f) {
            const Local great = InHurricane(storm, seconds, dx, dy);
            local.gloom = std::max(local.gloom, great.gloom);
            local.rain = std::max(local.rain, great.rain);
            if (great.gale > local.gale) {
                local.gale = great.gale;
                local.heading = great.heading;
            }
            continue;
        }
        const float ragged = 0.85f + 0.30f * Noise(dx / 420.0, dy / 420.0, static_cast<uint32_t>(storm.key));
        const float out = static_cast<float>(std::sqrt(dx * dx + dy * dy)) / storm.radius * ragged;
        const float shower = 0.70f + 0.45f * Noise(dx / 260.0 + seconds / 70.0, dy / 260.0, static_cast<uint32_t>(storm.key) + 1);
        local.gloom = std::max(local.gloom, storm.life * (1.0f - Smooth(1.0f, kReach * 0.85f, out)));
        const float rain = std::min(storm.peak * storm.life * shower, 1.0f) * (1.0f - Smooth(0.55f, 1.0f, out));
        local.rain = std::max(local.rain, rain);
        // Hail in bursts, near the middle; a hard storm brings its own wind, the way it goes.
        const float burst = Smooth(0.42f, 0.70f, Noise(dx / 190.0 + seconds / 45.0, dy / 190.0, static_cast<uint32_t>(storm.key) + 2));
        local.hail = std::max(local.hail, storm.hail * storm.life * burst * (1.0f - Smooth(0.35f, 0.62f, out)));
        const float gale = 0.40f * Smooth(0.55f, 1.0f, rain);
        if (gale > local.gale) {
            local.gale = gale;
            local.heading = std::atan2(storm.vy, storm.vx);
        }
    }
    return local;
}

// The client's one number for its weather: up to a quarter only the sky greys, from there on it falls (MapWeather.cpp).
inline float Intensity(const Local& local) { return std::min(0.25f * local.gloom + 0.75f * local.rain, 1.0f); }

// The storm's stroke in a slot of time (the clock divided by kStrikeSlot), if it has one.
inline bool StrikeIn(const Storm& storm, double seconds, int64_t slot, Strike& out) {
    if (Random(storm.key, slot, 20) >= 0.34f * storm.thunder) return false;
    out.at = (static_cast<double>(slot) + 0.5 * Random(storm.key, slot, 21)) * kStrikeSlot;
    const float around = 2.0f * kPi * Random(storm.key, slot, 22), away = 0.8f * storm.radius * std::sqrt(Random(storm.key, slot, 23));
    out.x = storm.x + storm.vx * (out.at - seconds) + away * std::cos(around);
    out.y = storm.y + storm.vy * (out.at - seconds) + away * std::sin(around);
    out.ground = Random(storm.key, slot, 24) < 0.55f;
    out.seed = static_cast<uint32_t>(Random(storm.key, slot, 25) * 16777216.0f);
    return true;
}

// How bright a stroke is so long after it began: it flickers two or three times down the same channel.
inline float StrikeLight(uint32_t seed, double age) {
    if (age < 0.0 || age >= kStrikeSeconds) return 0.0f;
    float light = 0.0f;
    float start = 0.0f, bright = 1.0f;
    for (uint32_t n = 0; n < 3; ++n) {
        const float since = static_cast<float>(age) - start;
        if (since >= 0.0f) light = std::max(light, bright * std::exp(-since / 0.07f));
        start += 0.09f + 0.10f * Random(seed, n, 30);
        bright = 0.45f + 0.45f * Random(seed, n, 31);
    }
    return light * (1.0f - Smooth(0.5f, 1.0f, static_cast<float>(age / kStrikeSeconds)));
}

// A bolt's joints: the channel from the cloud (down 0) to the ground (1), then its two branches, which end in the air.
// x and y: how far it has strayed sideways, of its length. light: of the piece to the next joint; 0 none, a new branch.
constexpr uint32_t kChannel = 17;
constexpr uint32_t kBranch = 6;
constexpr uint32_t kJoints = kChannel + 2 * kBranch;
struct Joint { float x, y, down, light; };
inline Joint BoltJoint(uint32_t seed, uint32_t n) {
    if (n < kChannel) {
        const float down = static_cast<float>(n) / (kChannel - 1);
        // It strays more and more, and every joint is a corner.
        return { 0.40f * (Noise(down * 3.0, 0.0, seed) - 0.5f) + 0.075f * (Random(seed, n, 41) - 0.5f),
            0.40f * (Noise(down * 3.0, 8.0, seed) - 0.5f) + 0.075f * (Random(seed, n, 42) - 0.5f), down, n + 1 < kChannel ? 1.0f : 0.0f };
    }
    const uint32_t branch = (n - kChannel) / kBranch, step = (n - kChannel) % kBranch;
    Joint joint = BoltJoint(seed, 3 + branch * 5 + static_cast<uint32_t>(3.0f * Random(seed, branch, 43)));
    const float around = 2.0f * kPi * Random(seed, branch, 44), length = 0.035f + 0.030f * Random(seed, branch, 45);
    for (uint32_t k = 1; k <= step; ++k) {
        joint.x += length * (std::cos(around) + 1.1f * (Random(seed, n - step + k, 46) - 0.5f));
        joint.y += length * (std::sin(around) + 1.1f * (Random(seed, n - step + k, 47) - 0.5f));
        joint.down += length * (0.7f + 0.6f * Random(seed, n - step + k, 48));
    }
    joint.light = step + 1 < kBranch ? 0.55f * (1.0f - static_cast<float>(step) / kBranch) : 0.0f;
    return joint;
}

enum class Kind : uint32_t { None, Rain, Snow, Dust };      // the client's weather types

// What falls from a storm on land with this air (degrees C) and humidity 0..1, and how much of its rain gets there: over
// dry land only the big storms do, and over desert they raise dust.
inline Kind Falls(float air, float humidity, float& rain) {
    if (humidity <= 0.02f) {
        rain = 0.0f;
        return Kind::None;
    }
    if (humidity < 0.22f && air > 4.0f) {
        rain = 0.85f * Smooth(0.35f, 0.95f, rain);
        return Kind::Dust;
    }
    const float lost = 0.6f * (1.0f - Smooth(0.12f, 0.48f, humidity));
    rain = std::max(rain - lost, 0.0f) / (1.0f - lost);
    return air < 1.0f ? Kind::Snow : Kind::Rain;
}

// Hard snow comes with a gale and is a blizzard, hard dust a sandstorm. Hail needs warm land to rise from.
inline void Season(Kind kind, float air, Local& local) {
    if (kind == Kind::Snow) local.gale = std::max(local.gale, Smooth(0.35f, 0.85f, local.rain));
    if (kind == Kind::Dust) local.gale = std::max(local.gale, 0.8f * Smooth(0.30f, 0.85f, local.rain));
    if (kind != Kind::Rain || air < 3.0f) local.hail = 0.0f;
}

// Humidity of the zones whose climate AreaClimate.cdbc leaves at the world's average and is not; -1: as the table says.
// 0: no weather at all (Outland's broken edges).
inline float ZoneHumidity(uint32_t zone) {
    static constexpr struct { uint32_t zone; float humidity; } kZones[] = {
        { 17, 0.30f }, { 14, 0.24f }, { 400, 0.18f }, { 405, 0.20f }, { 1377, 0.10f }, { 3, 0.14f }, { 51, 0.12f }, { 4, 0.20f },
        { 490, 0.90f }, { 357, 0.80f }, { 15, 0.90f }, { 331, 0.65f }, { 361, 0.60f }, { 141, 0.65f }, { 45, 0.60f }, { 47, 0.60f },
        { 3483, 0.12f }, { 3522, 0.28f }, { 3519, 0.60f }, { 3520, 0.0f }, { 3523, 0.0f },
    };
    for (const auto& row : kZones) if (row.zone == zone) return row.humidity;
    return -1.0f;
}

}  // namespace Storms

#endif
