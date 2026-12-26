#ifndef WOW_SOURCE_WORLDCLIENT_HD_BIRDLIFE_H
#define WOW_SOURCE_WORLDCLIENT_HD_BIRDLIFE_H

#include "WoW/Source/WorldClient/HD/NatureLife.h"

// Not in the original binary. The birds in the sky by day: which flocks a stretch of land has, how each of their birds
// flies, and its sprites. Pure functions of the place and the server's clock, so all players see the same ones. No
// client types: Tools/VulkanTests draws them on its own.
namespace BirdLife {

using namespace NatureLife;

enum Land { Mild, Dark, Desert, Cold };         // whose birds: crows in the dark ones, vultures over deserts
enum Bird { Songbird, Crow, Gull, Goose, Raptor, Vulture };

struct Build { float span, chord, beat; uint32_t body, wing, tip; float shape; };        // yards; beats a second; the shader's wing
// Larger than life, as all is in this world.
constexpr Build kLooks[] = {
    { 0.85f, 0.26f, 6.5f, 0x4A3F36, 0x574A3E, 0x2C2622, 0.0f },
    { 1.70f, 0.52f, 2.9f, 0x17171C, 0x1D1D24, 0x0D0D10, 1.0f },
    { 2.10f, 0.40f, 2.2f, 0xE9ECEE, 0xC3CAD0, 0x2A2C30, 0.0f },
    { 2.50f, 0.52f, 2.6f, 0x6E6250, 0x7E715C, 0x3B342B, 0.0f },
    { 3.60f, 0.90f, 1.6f, 0x4E3521, 0x664629, 0x2B1D14, 1.0f },
    { 3.80f, 1.00f, 1.4f, 0x221C1A, 0x3A302A, 0x171312, 1.0f },
};

constexpr float kReach = 420.0f;                // yards a bird is seen from
constexpr double kCell = 300.0;                 // of the flocks that stay about a place
constexpr double kPassage = 1600.0;             // of those that cross the land in a wedge
constexpr double kPassageSeconds = 420.0;

struct Flock {
    int64_t key;
    Bird bird;
    int32_t count;
    bool wedge;
    double x, y;            // where it is about; a wedge: where it is in the middle of its time
    float height;           // over the ground
    float heading;          // a wedge's
    float there;            // 0..1: it comes and goes, no blink
};

// Birds are out from first light to dusk.
inline float Awake(float day) { return Smooth(0.215f, 0.26f, day) * (1.0f - Smooth(0.80f, 0.85f, day)); }

inline float Chance(int64_t key, uint32_t what) { return Unit(static_cast<int32_t>(key), static_cast<int32_t>(key >> 32), 900u + what); }

// The flocks about a place. water(x, y): how much of it there is there, 0..1.
template <typename Water> void Collect(int32_t map, Land land, double seconds, double x, double y, float density, const Water& water, std::vector<Flock>& out) {
    out.clear();
    const auto cell = [](double at, double side) { return static_cast<int32_t>(std::floor(at / side)); };
    const double wide = kReach + 200.0;
    for (int32_t i = cell(x - wide, kCell); i <= cell(x + wide, kCell); ++i) {
        for (int32_t j = cell(y - wide, kCell); j <= cell(y + wide, kCell); ++j) {
            Flock flock = {};
            flock.key = static_cast<int64_t>(i * 7 + map * 1013) << 32 | static_cast<uint32_t>(j);
            flock.x = (i + 0.2 + 0.6 * Chance(flock.key, 1)) * kCell;
            flock.y = (j + 0.2 + 0.6 * Chance(flock.key, 2)) * kCell;
            // Each stays some ten minutes; then the place has others, or none.
            const double beat = seconds / 600.0 + Chance(flock.key, 3);
            const int64_t turn = static_cast<int64_t>(std::floor(beat));
            const float age = static_cast<float>(beat - std::floor(beat));
            flock.there = Smooth(0.0f, 0.03f, age) * (1.0f - Smooth(0.97f, 1.0f, age));
            flock.key ^= turn * 2654435761;
            const float sea = water(static_cast<float>(flock.x), static_cast<float>(flock.y)), what = Chance(flock.key, 4), size = Chance(flock.key, 5);
            if (Chance(flock.key, 6) >= 0.42f * density) continue;
            if (sea > 0.35f) flock.bird = Gull;
            else if (land == Dark) flock.bird = Crow;
            else if (land == Desert) flock.bird = Vulture;
            else flock.bird = what < (land == Cold ? 0.55f : 0.33f) ? Raptor : land == Cold || what > 0.88f ? Crow : Songbird;
            const float counts[][2] = { { 11, 17 }, { 4, 8 }, { 4, 6 }, { 7, 8 }, { 1, 1.6f }, { 2, 4 } }, heights[][2] = { { 13, 16 }, { 13, 17 }, { 9, 14 }, { 60, 40 }, { 34, 34 }, { 26, 24 } };
            flock.count = static_cast<int32_t>(counts[flock.bird][0] + counts[flock.bird][1] * size);
            flock.height = heights[flock.bird][0] + heights[flock.bird][1] * Chance(flock.key, 7);
            out.push_back(flock);
        }
    }
    if (land == Dark || land == Desert) return;
    const double flown = kPassageSeconds * 7.5 + kReach;     // from home to where it is still seen
    for (int32_t i = cell(x - flown, kPassage); i <= cell(x + flown, kPassage); ++i) {
        for (int32_t j = cell(y - flown, kPassage); j <= cell(y + flown, kPassage); ++j) {
            Flock flock = {};
            flock.key = static_cast<int64_t>(i * 7 + 3 + map * 1013) << 32 | static_cast<uint32_t>(j);
            const double beat = seconds / kPassageSeconds + Chance(flock.key, 1);
            const double turn = std::floor(beat);
            flock.key ^= static_cast<int64_t>(turn) * 2654435761;
            if (Chance(flock.key, 2) >= 0.45f * density) continue;
            flock.bird = Goose;
            flock.wedge = true;
            flock.there = Smooth(0.0f, 0.03f, static_cast<float>(beat - turn)) * (1.0f - Smooth(0.97f, 1.0f, static_cast<float>(beat - turn)));
            flock.count = 7 + static_cast<int32_t>(8 * Chance(flock.key, 3));
            flock.height = 60.0f + 40.0f * Chance(flock.key, 4);
            flock.heading = 2.0f * kPi * Chance(flock.key, 5);
            const double gone = (beat - turn - 0.5) * kPassageSeconds * 15.0;       // yards
            flock.x = (i + Chance(flock.key, 6)) * kPassage + std::cos(flock.heading) * gone;
            flock.y = (j + Chance(flock.key, 7)) * kPassage + std::sin(flock.heading) * gone;
            if (std::hypot(flock.x - x, flock.y - y) > wide) continue;
            out.push_back(flock);
        }
    }
}

// Where one of its birds is, from the flock's x, y and height. One function of the time, so it never jumps.
inline V3 At(const Flock& flock, int32_t n, double seconds) {
    const float own = Unit(n, static_cast<int32_t>(flock.key), 931), other = Unit(n, static_cast<int32_t>(flock.key), 932), third = Unit(n, static_cast<int32_t>(flock.key), 933);
    const auto wave = [&](double rate, float phase) { return static_cast<float>(std::sin(std::fmod(seconds * rate, 2.0 * kPi) + phase * 2.0f * kPi)); };
    if (flock.wedge) {
        const int32_t row = (n + 1) / 2;
        const float back = -2.7f * row + 0.35f * wave(0.5, own), side = (n % 2 ? 2.2f : -2.2f) * row + 0.35f * wave(0.4, other), c = std::cos(flock.heading), s = std::sin(flock.heading);
        return { c * back - s * side, s * back + c * side, 0.5f * wave(0.6, third) };
    }
    const float a = Chance(flock.key, 11), b = Chance(flock.key, 12), way = a < 0.5f ? 1.0f : -1.0f;
    if (flock.bird == Raptor || flock.bird == Vulture) {
        // Rounds in the rising air, each at its own height.
        const float radius = 17.0f + 17.0f * own, turn = static_cast<float>(std::fmod(seconds * way * 8.5 / radius, 2.0 * kPi)) + 2.0f * kPi * (other + n * 0.37f);
        return { radius * std::cos(turn) + 28.0f * wave(0.021, a), radius * std::sin(turn) + 28.0f * wave(0.017, b), (n - 1) * 4.5f + 5.0f * wave(0.05, third) };
    }
    if (flock.bird == Gull) {
        const float radius = 9.0f + 15.0f * own, turn = static_cast<float>(std::fmod(seconds * (n % 2 ? way : -way) * 7.0 / radius, 2.0 * kPi)) + 2.0f * kPi * other;
        return { radius * std::cos(turn) + 26.0f * wave(0.05 + 0.03 * third, a + own), radius * std::sin(turn) + 26.0f * wave(0.04 + 0.03 * own, b + third), 4.5f * wave(0.31 + 0.2 * other, own) };
    }
    // One path for all, wide rounds that never quite repeat and never stand still, each bird a little behind and beside, all wheeling about its middle.
    const double late = seconds - 1.1 * own;
    const auto path = [&](double rate, float phase) { return static_cast<float>(std::sin(std::fmod(late * rate, 2.0 * kPi) + phase * 2.0f * kPi)); };
    const float quick = flock.bird == Crow ? 0.7f : 1.0f, loose = flock.bird == Crow ? 1.7f : 1.0f;
    const float radius = loose * (1.2f + 4.6f * std::sqrt(other)) * (1.0f + 0.35f * wave(0.23, a)), turn = static_cast<float>(std::fmod(seconds * way * 0.33 * quick / loose, 2.0 * kPi)) + 2.0f * kPi * third;
    return { 84.0f * path(way * 0.083 * quick, a) + 9.0f * path(0.21 * quick, b) + radius * std::cos(turn), 84.0f * path(way * 0.083 * quick, a + 0.25f) + 9.0f * path(0.19 * quick, a) + radius * std::sin(turn),
        5.5f * path(0.17, a + b) + loose * (1.5f * wave(0.7, own) + 2.6f * (third - 0.5f)) };
}

// How far its wings are up, radians. Small ones beat in bursts, soarers seldom.
inline float Beat(const Flock& flock, int32_t n, double seconds) {
    const float own = Unit(n, static_cast<int32_t>(flock.key), 941), other = Unit(n, static_cast<int32_t>(flock.key), 942);
    const float beat = 0.62f * static_cast<float>(std::sin(std::fmod(seconds * kLooks[flock.bird].beat * (0.92 + 0.16 * own) * 2.0 * kPi, 2.0 * kPi) + own * 40.0f));
    const float mood = static_cast<float>(std::sin(std::fmod(seconds * (0.5 + 0.5 * other), 2.0 * kPi) + other * 40.0f));
    const float still = flock.bird == Raptor || flock.bird == Vulture ? Smooth(0.90f, 0.70f, mood) : flock.bird == Gull ? Smooth(0.35f, 0.0f, mood) : flock.bird == Songbird ? Smooth(0.45f, 0.70f, mood) : 0.0f;
    const float held = flock.bird == Vulture ? 0.30f : flock.bird == Songbird ? -0.25f : 0.12f;
    return beat + (held - beat) * still;
}

// at: from the camera. flies: its way, any length; bank: how much it leans into its turn, radians.
inline void PutBird(std::vector<Sprite>& out, const Scene& scene, V3 at, V3 flies, float bank, Bird bird, float beat, float own, float opacity) {
    const Build& look = kLooks[bird];
    const float size = 0.88f + 0.24f * own, half = look.span * size * 0.5f, chord = look.chord * size * 0.5f;
    const V3 ahead = Unit3({ flies.x, flies.y, std::clamp(flies.z, -4.0f, 4.0f) }), level = Unit3(Cross(V3{ 0.0f, 0.0f, 1.0f }, ahead)), up = Cross(ahead, level);
    const V3 left = level * std::cos(bank) + up * std::sin(bank), top = up * std::cos(bank) - level * std::sin(bank);
    // Its underside, which one sees, has the light of the ground and the sky.
    const V3 wing = scene.Lit(Rgb(look.wing), 0.45f), tip = scene.Lit(Rgb(look.tip), 0.45f), body = scene.Lit(Rgb(look.body), 0.55f);
    for (float side : { -1.0f, 1.0f }) {
        const V3 out1 = left * (side * std::cos(beat)) + top * std::sin(beat);
        Put(out, scene, BirdWing, at + out1 * half, out1 * half, ahead * chord, opacity, own, wing, 0.0f, tip, look.shape);
    }
    PutRibbon(out, scene, BirdBody, at - ahead * (half * 0.52f), at + ahead * (half * 0.46f), half * 0.115f, opacity, own, body, tip);
}

}  // namespace BirdLife

#endif
