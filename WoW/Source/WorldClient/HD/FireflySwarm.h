#ifndef WOW_SOURCE_WORLDCLIENT_HD_FIREFLYSWARM_H
#define WOW_SOURCE_WORLDCLIENT_HD_FIREFLYSWARM_H

#include <algorithm>
#include <cmath>
#include <cstdint>

// Not in the original binary. Where each firefly lives and how it flies and glows: pure functions of its place in the
// world and the time, so a meadow keeps its fireflies wherever the player goes and nothing is simulated or stored.
// No client types: Tools/Fireflies tests it on its own.
namespace FireflySwarm {

constexpr float kCell = 4.0f;           // yards: the world grid the fireflies are laid out on
constexpr int32_t kSlots = 3;           // the most fireflies of one cell
constexpr float kReach = 90.0f;         // yards from the camera
constexpr float kReachFade = 20.0f;     // they fade in over the last of it
constexpr float kLightYards = 3.5f;     // how far one lights the ground
constexpr float kHaloYards = 0.9f;      // the glow around the body
constexpr float kWander = 2.3f;         // the most one strays sideways from its anchor
constexpr float kLowest = 0.45f;        // yards over the ground
constexpr float kPi = 3.14159265f;

struct Fly {
    float x, y;         // world
    float height;       // over the ground plane under it
    float glow;         // 0..1
    float colour[3];
};

inline uint32_t Hash(int32_t i, int32_t j, uint32_t salt) {
    uint32_t h = static_cast<uint32_t>(i) * 0x8DA6B343u ^ static_cast<uint32_t>(j) * 0xD8163841u ^ salt * 0xCB1AB31Fu;
    h = (h ^ (h >> 16)) * 0x7FEB352Du;
    h = (h ^ (h >> 15)) * 0x846CA68Bu;
    return h ^ (h >> 16);
}

inline float Unit(int32_t i, int32_t j, uint32_t salt) {
    return static_cast<float>(Hash(i, j, salt) >> 8) / 16777216.0f;
}

inline float Smooth(float low, float high, float x) {
    const float t = std::clamp((x - low) / (high - low), 0.0f, 1.0f);
    return t * t * (3.0f - 2.0f * t);
}

// Fireflies a cell wants at density 1, 0.1 to 1: they gather in drifts some 25 yards across.
inline float Clump(int32_t i, int32_t j) {
    const float x = i / 6.0f, y = j / 6.0f;
    const int32_t x0 = static_cast<int32_t>(std::floor(x)), y0 = static_cast<int32_t>(std::floor(y));
    const float fx = Smooth(0.0f, 1.0f, x - x0), fy = Smooth(0.0f, 1.0f, y - y0);
    const float a = Unit(x0, y0, 99) + (Unit(x0 + 1, y0, 99) - Unit(x0, y0, 99)) * fx;
    const float b = Unit(x0, y0 + 1, 99) + (Unit(x0 + 1, y0 + 1, 99) - Unit(x0, y0 + 1, 99)) * fx;
    return 0.1f + 0.9f * Smooth(0.25f, 0.75f, a + (b - a) * fy);
}

inline bool Exists(int32_t i, int32_t j, int32_t slot, float density) {
    return Unit(i, j, 10 + slot) < density * Clump(i, j) - slot;
}

// How much of the night it is, 0..1, from the day's fraction (0 midnight, 0.5 noon): up from 19:15 to 20:40, gone
// between 4:50 and 6:00.
inline float Night(float day) {
    return day > 0.5f ? Smooth(0.802f, 0.861f, day) : 1.0f - Smooth(0.201f, 0.25f, day);
}

inline Fly At(int32_t i, int32_t j, int32_t slot, double seconds) {
    const uint32_t salt = 20 + 16 * slot;
    const auto unit = [&](uint32_t n) { return Unit(i, j, salt + n); };
    const auto wave = [&](double t, float rate, uint32_t n) { return static_cast<float>(std::sin(t * rate + unit(n) * 2.0f * kPi)); };

    // Its own clock runs slow, then fast: it hangs in the air, then darts on.
    const float pace = 0.5f + 0.5f * unit(0);
    const double t = seconds + 0.85 / pace * std::sin(seconds * pace + unit(1) * 2.0f * kPi);

    Fly fly;
    fly.x = (i + unit(2)) * kCell + 1.5f * wave(t, 0.30f + 0.25f * unit(3), 4) + 0.7f * wave(t, 0.9f + 0.7f * unit(5), 6);
    fly.y = (j + unit(7)) * kCell + 1.5f * wave(t, 0.30f + 0.25f * unit(8), 9) + 0.7f * wave(t, 0.9f + 0.7f * unit(10), 11);

    // A soft steady glow, and a flash every few seconds that rises fast, fades slowly and lifts the firefly with it.
    const double period = 3.5 + 3.5 * unit(12);
    const double beat = seconds / period + unit(13);
    const float since = static_cast<float>((beat - std::floor(beat)) * period);
    const float flash = Smooth(0.0f, 0.25f, since) * (1.0f - Smooth(0.35f, 1.9f, since));
    fly.glow = 0.22f + 0.78f * flash;
    fly.height = kLowest + 0.35f + 1.9f * unit(14) * unit(14) + 0.35f * wave(t, 0.7f + 0.5f * unit(15), 0) + 0.25f * flash;

    // Yellow-green to amber.
    const float warm = unit(1) * unit(1);
    fly.colour[0] = 0.72f + 0.28f * warm;
    fly.colour[1] = 1.0f - 0.22f * warm;
    fly.colour[2] = 0.28f - 0.06f * warm;
    return fly;
}

}  // namespace FireflySwarm

#endif
