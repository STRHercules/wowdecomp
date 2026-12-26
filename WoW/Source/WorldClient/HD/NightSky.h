#ifndef WOW_SOURCE_WORLDCLIENT_HD_NIGHTSKY_H
#define WOW_SOURCE_WORLDCLIENT_HD_NIGHTSKY_H

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <vector>

// Not in the original binary. What is in the night sky and where: the star catalogue with Esteria's constellations, how
// the sky turns, the shooting stars and the comet. Pure functions of the date and time, so every player sees the same
// sky. No client types: Tools/VulkanTests tests it on its own.
//
// World axes: +x north, +y west, +z up. The celestial frame has the pole at +z; right ascension and declination in
// degrees, as on a real star map.
namespace NightSky {

constexpr float kPi = 3.14159265f;
constexpr float kDegree = kPi / 180.0f;
constexpr float kLatitude = 40.0f;          // how high the pole stands over the northern horizon
constexpr uint32_t kFieldStars = 7400;      // over the whole sphere; about half are up
constexpr uint32_t kColumns = 1024;         // sprites in one block of the table
constexpr uint32_t kTableRows = 24;         // 3 texels each: 8192 sprites
constexpr double kMeteorSlot = 8.0;         // seconds; each has at most one shooting star
constexpr double kCometDays = 45.0;         // each span of days has one comet...
constexpr double kCometNights = 9.0;        // ...in sight for this many of them

struct Vec {
    float x, y, z;
};

inline Vec operator+(Vec a, Vec b) { return { a.x + b.x, a.y + b.y, a.z + b.z }; }
inline Vec operator*(Vec a, float s) { return { a.x * s, a.y * s, a.z * s }; }
inline float Dot(Vec a, Vec b) { return a.x * b.x + a.y * b.y + a.z * b.z; }
inline Vec Unit(Vec a) { return a * (1.0f / std::sqrt(Dot(a, a))); }

// One thing the shaders draw, three texels of the table: a glowing dot, or a streak from its head to its tail.
struct Sprite {
    Vec head;
    float headRadius;       // degrees
    Vec tail;               // the same as head: a dot
    float tailRadius;
    float colour[3];
    float twinkle;          // 0..1 how much it scintillates; under 0 it is a constellation line, even along its length
};
static_assert(sizeof(Sprite) == 12 * sizeof(float));

inline float Random(int64_t key, uint32_t salt) {
    uint32_t h = static_cast<uint32_t>(key) * 0x8DA6B343u ^ static_cast<uint32_t>(key >> 32) * 0xD8163841u ^ salt * 0xCB1AB31Fu;
    h = (h ^ (h >> 16)) * 0x7FEB352Du;
    h = (h ^ (h >> 15)) * 0x846CA68Bu;
    h ^= h >> 16;
    return static_cast<float>(h >> 8) / 16777216.0f;
}

inline float Smooth(float low, float high, float x) {
    const float t = std::clamp((x - low) / (high - low), 0.0f, 1.0f);
    return t * t * (3.0f - 2.0f * t);
}

// How much of the stars is out, 0..1, by the day's fraction (0 midnight, 0.5 noon): first ones at 19:45, all by 21:45,
// fading from 4:15, gone by 5:45. The stock stars only begin at 22:30.
inline float Night(float day) {
    return day > 0.5f ? Smooth(0.823f, 0.906f, day) : 1.0f - Smooth(0.177f, 0.240f, day);
}

inline Vec Celestial(float ascension, float declination) {
    const float a = ascension * kDegree, d = declination * kDegree;
    return { std::cos(a) * std::cos(d), std::sin(a) * std::cos(d), std::sin(d) };
}

// The celestial frame's axes in the world. One turn a day from east to west, and a little more each day, so the seasons
// bring other constellations.
struct Frame {
    Vec x, y, z;

    Vec ToWorld(Vec v) const { return x * v.x + y * v.y + z * v.z; }
};

inline Frame Turned(double days) {
    const double turns = days + days / 365.25;
    const float angle = static_cast<float>((turns - std::floor(turns)) * 2.0 * 3.14159265358979);
    const float c = std::cos(angle), s = std::sin(angle);
    const float cl = std::cos(kLatitude * kDegree), sl = std::sin(kLatitude * kDegree);
    const Vec meridian = { -sl, 0.0f, cl }, west = { 0.0f, 1.0f, 0.0f };
    return { meridian * c + west * s, meridian * s + west * -c, { cl, 0.0f, sl } };
}

// The Milky Way's axis; Nebula.frag has the same.
inline Vec GalacticPole() { return Unit({ 0.48f, -0.62f, 0.62f }); }

// ---- constellations ----

struct Point {
    float x, y;             // degrees from the middle, right and up as seen high in the south
    int32_t grade;          // 1 the brightest, to 3
};

struct Constellation {
    const char* name;
    float ascension, declination;
    std::vector<Point> stars;
    std::vector<std::pair<int32_t, int32_t>> lines;
};

inline const std::vector<Constellation>& Constellations() {
    static const std::vector<Constellation> all = {
        { "The Runeblade", 20, 25,
            { { 0, 11, 1 }, { -1.1f, 4, 3 }, { 1.1f, 4, 3 }, { 0, -2, 1 }, { -4, -2, 2 }, { 4, -2, 2 }, { -5.4f, 0.4f, 3 }, { 5.4f, 0.4f, 3 }, { 0, -5, 3 }, { 0, -8, 2 } },
            { { 0, 1 }, { 0, 2 }, { 1, 3 }, { 2, 3 }, { 3, 4 }, { 3, 5 }, { 4, 6 }, { 5, 7 }, { 3, 8 }, { 8, 9 } } },
        { "The Dragon", 62, 52,
            { { -11, 3.5f, 2 }, { -9, 5.5f, 1 }, { -6, 3.5f, 3 }, { -2, 1.5f, 2 }, { 3, 0, 2 }, { 7, -1.5f, 3 }, { 10, 0.5f, 3 }, { 12.5f, 3, 2 }, { -1, 7, 3 }, { 4, 10.5f, 1 }, { 4.5f, 5.5f, 3 }, { -3, -3, 3 } },
            { { 0, 1 }, { 1, 2 }, { 2, 3 }, { 3, 4 }, { 4, 5 }, { 5, 6 }, { 6, 7 }, { 3, 8 }, { 8, 9 }, { 9, 10 }, { 10, 4 }, { 3, 11 } } },
        { "The White Stag", 105, 8,
            { { -7.5f, 3, 3 }, { -5, 5, 1 }, { -6, 8.5f, 3 }, { -8.5f, 11, 2 }, { -3, 8.5f, 3 }, { -0.5f, 11.5f, 2 }, { -3, 1.5f, 2 }, { 4.5f, 1.5f, 2 }, { -2.8f, -6, 2 }, { 5.8f, -6, 2 } },
            { { 0, 1 }, { 1, 2 }, { 2, 3 }, { 1, 4 }, { 4, 5 }, { 1, 6 }, { 6, 7 }, { 6, 8 }, { 7, 9 } } },
        { "The Silver Hammer", 150, 38,
            { { -4.5f, 8, 2 }, { 4.5f, 8, 1 }, { 4.5f, 3.8f, 2 }, { -4.5f, 3.8f, 2 }, { 0, 3.8f, 3 }, { 0, -1.5f, 3 }, { 0, -8, 1 } },
            { { 0, 1 }, { 1, 2 }, { 2, 4 }, { 4, 3 }, { 3, 0 }, { 4, 5 }, { 5, 6 } } },
        { "The Moon Mother", 195, 12,
            { { 1.6f, 6, 1 }, { -2.6f, 5.4f, 3 }, { -5.6f, 2.4f, 2 }, { -5.6f, -2.4f, 2 }, { -2.6f, -5.4f, 3 }, { 1.6f, -6, 1 }, { -1.2f, 2.8f, 3 }, { -2.1f, 0, 3 }, { -1.2f, -2.8f, 3 }, { 3.4f, 0, 1 } },
            { { 0, 1 }, { 1, 2 }, { 2, 3 }, { 3, 4 }, { 4, 5 }, { 5, 8 }, { 8, 7 }, { 7, 6 }, { 6, 0 } } },
        { "The Frost Wolf", 235, 42,
            { { -4.5f, 10.5f, 1 }, { -1, 7.5f, 2 }, { 1, 9.3f, 3 }, { 0.3f, 3.5f, 3 }, { -2, -0.5f, 2 }, { -2.8f, -6.5f, 2 }, { 5.5f, 0.5f, 1 }, { 4.6f, -3, 3 }, { 7, -6.5f, 2 }, { 10.5f, 3.2f, 2 } },
            { { 0, 1 }, { 1, 2 }, { 1, 3 }, { 3, 4 }, { 4, 5 }, { 3, 6 }, { 6, 7 }, { 7, 8 }, { 6, 9 } } },
        { "The Voyager", 275, -8,
            { { -9, 1, 2 }, { -5, -4, 2 }, { 5, -4, 2 }, { 8.5f, 1.8f, 1 }, { 0, 0.3f, 3 }, { 0, 10.5f, 1 }, { 6, 3.2f, 3 }, { -5.5f, 3, 3 } },
            { { 0, 1 }, { 1, 2 }, { 2, 3 }, { 3, 4 }, { 4, 0 }, { 4, 5 }, { 5, 6 }, { 6, 4 }, { 5, 7 }, { 7, 4 } } },
        { "The Frozen Crown", 310, 30,
            { { -6, -3.5f, 2 }, { 0, -4.3f, 3 }, { 6, -3.5f, 2 }, { 8, 5, 2 }, { 3.5f, 0.3f, 3 }, { 0, 8.5f, 1 }, { -3.5f, 0.3f, 3 }, { -8, 5, 2 } },
            { { 0, 1 }, { 1, 2 }, { 2, 3 }, { 3, 4 }, { 4, 5 }, { 5, 6 }, { 6, 7 }, { 7, 0 } } },
        { "The Murloc", 345, -12,
            { { -2.2f, 3, 1 }, { 2.2f, 3, 1 }, { 0, 7.5f, 3 }, { -3, -1, 3 }, { 0, -2.4f, 3 }, { 3, -1, 3 }, { -7, 1.5f, 2 }, { 7, 1.5f, 2 }, { -2.5f, -7, 2 }, { 2.5f, -7, 2 } },
            { { 0, 2 }, { 2, 1 }, { 0, 3 }, { 3, 4 }, { 4, 5 }, { 5, 1 }, { 3, 6 }, { 5, 7 }, { 4, 8 }, { 4, 9 } } },
    };
    return all;
}

inline Vec StarOf(const Constellation& c, const Point& p) {
    const float a = c.ascension * kDegree, d = c.declination * kDegree;
    const Vec right = { std::sin(a), -std::cos(a), 0.0f };       // toward falling right ascension: west
    const Vec up = { -std::sin(d) * std::cos(a), -std::sin(d) * std::sin(a), std::cos(d) };
    return Unit(Celestial(c.ascension, c.declination) + right * std::tan(p.x * kDegree) + up * std::tan(p.y * kDegree));
}

// ---- catalogue ----

// `light` is how bright it looks: up to 1 a dot of that brightness, past it a larger one.
inline Sprite Star(Vec at, float light, float warmth, float twinkle) {
    static constexpr float kColours[4][3] = { { 0.66f, 0.78f, 1.0f }, { 0.92f, 0.95f, 1.0f }, { 1.0f, 0.90f, 0.72f }, { 1.0f, 0.70f, 0.46f } };
    const float at3 = std::clamp(warmth, 0.0f, 0.999f) * 3.0f;
    const int32_t n = static_cast<int32_t>(at3);
    const float peak = std::min(light, 1.0f);
    const float radius = 0.050f * std::pow(std::max(light, 1.0f), 0.65f);
    Sprite s = { at, radius, at, radius, {}, twinkle };
    for (int32_t c = 0; c < 3; ++c) s.colour[c] = peak * (kColours[n][c] + (kColours[n + 1][c] - kColours[n][c]) * (at3 - n));
    return s;
}

struct Catalogue {
    std::vector<Sprite> sprites;    // the stars, then the constellations' lines
    uint32_t stars = 0;
};

inline Catalogue MakeCatalogue() {
    Catalogue made;
    const Vec galaxy = GalacticPole();
    uint32_t salt = 1;
    for (uint32_t n = 0; n < kFieldStars; ++n) {
        Vec at;
        float share, off;
        // More of them along the Milky Way.
        do {
            const float z = 2.0f * Random(n, salt) - 1.0f, a = 2.0f * kPi * Random(n, salt + 1);
            const float r = std::sqrt(std::max(1.0f - z * z, 0.0f));
            at = { r * std::cos(a), r * std::sin(a), z };
            off = Dot(at, galaxy) / 0.22f;
            share = Random(n, salt + 2);
            salt += 3;
        } while (share > 0.38f + 0.62f * std::exp(-off * off));
        // As in the real sky, each step fainter has some three times the stars.
        const float rank = std::max(Random(n, salt), 1.0e-5f);
        float light = 0.34f * std::pow(rank, -0.35f);
        ++salt;
        for (const Constellation& c : Constellations()) {
            // Bright strangers would spoil its shape.
            if (Dot(at, Celestial(c.ascension, c.declination)) > 0.965f) light = std::min(light, 0.55f);
        }
        const float warmth = Random(n, salt), sparkle = Random(n, salt + 1);
        salt += 2;
        made.sprites.push_back(Star(at, std::min(light, 3.2f), warmth * warmth * 1.1f, 0.25f + 0.55f * sparkle));
    }
    int64_t key = 1000000;
    for (const Constellation& c : Constellations()) {
        for (const Point& p : c.stars) {
            const float light = p.grade == 1 ? 4.2f : p.grade == 2 ? 2.5f : 1.5f;
            made.sprites.push_back(Star(StarOf(c, p), light, 0.7f * Random(key, 1), 0.35f));
            ++key;
        }
    }
    made.stars = static_cast<uint32_t>(made.sprites.size());
    for (const Constellation& c : Constellations()) {
        for (const auto& [from, to] : c.lines) {
            const Vec a = StarOf(c, c.stars[from]), b = StarOf(c, c.stars[to]);
            // Short of the stars at both ends.
            const float gap = 0.55f * kDegree / std::max(std::acos(std::clamp(Dot(a, b), -1.0f, 1.0f)), 1.5f * kDegree);
            made.sprites.push_back({ Unit(a * (1 - gap) + b * gap), 0.03f, Unit(b * (1 - gap) + a * gap), 0.03f, { 0.13f, 0.19f, 0.32f }, -1.0f });
        }
    }
    return made;
}

// ---- shooting stars ----

// The one of this moment, if there is one, in world directions. `seconds` is UTC, the same for everyone; `rate` 1 has
// one every half a minute or so over the whole sky.
inline bool Meteor(double seconds, float rate, Sprite& out) {
    const int64_t slot = static_cast<int64_t>(std::floor(seconds / kMeteorSlot));
    const auto unit = [&](uint32_t n) { return Random(slot, 700 + n); };
    if (unit(0) >= 0.3f * rate) return false;
    const bool fireball = unit(1) < 0.1f;
    const float lasts = fireball ? 1.3f + 0.9f * unit(2) : 0.45f + 0.6f * unit(2);
    const float since = static_cast<float>(seconds - slot * kMeteorSlot) - 4.8f * unit(3);
    constexpr float kTail = 0.45f;                          // of its path
    const float done = since / lasts;
    if (done <= 0.0f || done >= 1.0f + kTail) return false;

    const float azimuth = 2.0f * kPi * unit(4), height = (28.0f + 42.0f * unit(5)) * kDegree;
    const Vec from = { std::cos(azimuth) * std::cos(height), std::sin(azimuth) * std::cos(height), std::sin(height) };
    const Vec side = { -std::sin(azimuth), std::cos(azimuth), 0.0f };
    const Vec down = { std::cos(azimuth) * std::sin(height), std::sin(azimuth) * std::sin(height), -std::cos(height) };
    const float heading = (unit(6) - 0.5f) * 2.6f;          // from straight down
    const Vec along = side * std::sin(heading) + down * std::cos(heading);
    const float path = (fireball ? 26.0f : 11.0f + 13.0f * unit(7)) * kDegree;
    const auto at = [&](float share) { return from * std::cos(share * path) + along * std::sin(share * path); };

    const float head = std::min(done, 1.0f), tail = std::max(done - kTail, 0.0f);
    const float light = (fireball ? 1.6f : 0.45f + 0.5f * unit(8)) * Smooth(0.0f, 0.25f, done) * (1.0f - Smooth(0.85f, 1.0f + kTail, done));
    const float green = fireball ? 0.6f + 0.4f * unit(9) : 0.25f * unit(9);
    out = { at(head), fireball ? 0.085f : 0.045f, at(tail), 0.012f, { light * (0.95f - 0.35f * green), light, light * (1.0f - 0.25f * green) }, 0.0f };
    return true;
}

// ---- comet ----

// How bright the comet of this day is, 0..1; most nights there is none.
inline float CometLight(double days) {
    const int64_t span = static_cast<int64_t>(std::floor(days / kCometDays));
    const double start = span * kCometDays + (kCometDays - kCometNights) * Random(span, 900);
    const float through = static_cast<float>((days - start) / kCometNights);
    return through <= 0.0f || through >= 1.0f ? 0.0f : std::pow(std::sin(through * kPi), 0.6f);
}

constexpr uint32_t kCometSprites = 8;

// The comet in celestial directions: its head, a bent fan of dust and a straight blue tail of gas. It stands near the
// pole, so it is up all night, and moves a little from night to night.
inline void Comet(double days, float light, Sprite out[kCometSprites]) {
    const int64_t span = static_cast<int64_t>(std::floor(days / kCometDays));
    const float moved = static_cast<float>(days - span * kCometDays);
    const float a = 360.0f * Random(span, 901) + 1.6f * moved, d = 54.0f + 8.0f * Random(span, 902);
    const Vec head = Celestial(a, d);
    const Vec east = { -std::sin(a * kDegree), std::cos(a * kDegree), 0.0f };
    const Vec north = { -std::sin(d * kDegree) * std::cos(a * kDegree), -std::sin(d * kDegree) * std::sin(a * kDegree), std::cos(d * kDegree) };
    const float leaning = 2.0f * kPi * Random(span, 903);
    const auto away = [&](float degrees, float bend) {
        const float t = leaning + bend * kDegree;
        return Unit(head + (east * std::cos(t) + north * std::sin(t)) * std::tan(degrees * kDegree));
    };
    const auto put = [&](uint32_t n, float reach, float bend, float r0, float r1, float r, float g, float b) {
        out[n] = { head, r0, reach > 0.0f ? away(reach, bend) : head, r1, { r * light, g * light, b * light }, 0.0f };
    };
    put(0, 0.0f, 0.0f, 0.10f, 0.10f, 1.00f, 1.00f, 0.92f);
    put(1, 0.0f, 0.0f, 0.38f, 0.38f, 0.16f, 0.34f, 0.30f);
    put(2, 19.0f, -7.0f, 0.10f, 0.24f, 0.24f, 0.42f, 0.70f);      // gas
    put(3, 16.0f, 2.0f, 0.14f, 0.90f, 0.38f, 0.34f, 0.27f);       // dust
    put(4, 14.5f, 7.0f, 0.14f, 1.00f, 0.32f, 0.28f, 0.22f);
    put(5, 12.0f, 12.0f, 0.14f, 1.00f, 0.24f, 0.20f, 0.15f);
    put(6, 9.0f, 18.0f, 0.14f, 0.90f, 0.16f, 0.13f, 0.10f);
    put(7, 5.0f, 4.0f, 0.16f, 0.55f, 0.26f, 0.25f, 0.21f);
}

}  // namespace NightSky

#endif
