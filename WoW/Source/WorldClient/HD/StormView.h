#ifndef WOW_SOURCE_WORLDCLIENT_HD_STORMVIEW_H
#define WOW_SOURCE_WORLDCLIENT_HD_STORMVIEW_H

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <vector>

#include "WoW/Source/WorldClient/Storms.h"

// Not in the original binary. What Shaders/Storm.frag is given: the far storms and the bolts alight, about the camera.
// No client types: Tools/VulkanTests draws with it too.
namespace StormView {

constexpr uint32_t kStorms = 4;             // drawn at once, the nearest
constexpr uint32_t kBolts = 3;
constexpr uint32_t kFirstStorm = 9;         // rows of the constants; the first six are the camera's
constexpr uint32_t kFirstBolt = kFirstStorm + 2 * kStorms;
constexpr uint32_t kEyeRow = kFirstBolt + kBolts * (1 + Storms::kJoints);
constexpr uint32_t kRows = kEyeRow + 1;
constexpr uint32_t kNoiseSize = 256;
constexpr float kFar = 7000.0f;             // yards; as StormFronts::kSeen
constexpr float kBase = 330.0f;             // the clouds' underside over the land

struct Lit { Storms::Strike strike; float light; };

struct Look {
    double camera[3];
    float ground;                           // the land's height
    float yield;                            // 0..1 of the storms' worst that this land gets
    bool dust;
    float overcast;                         // 0..1 how closed the sky is here
    float fog[3], light[3];                 // the haze at the horizon; the sun or moon on the clouds
    double seconds;
};

inline void Row(float* row, float x, float y, float z, float w) {
    row[0] = x;
    row[1] = y;
    row[2] = z;
    row[3] = w;
}

// Rows 6 and on. False: nothing to draw.
inline bool Fill(const Look& look, std::vector<Storms::Storm> storms, const std::vector<Lit>& bolts, float rows[kRows][4]) {
    const auto away = [&](const Storms::Storm& s) { return std::hypot(s.x - look.camera[0], s.y - look.camera[1]); };
    std::sort(storms.begin(), storms.end(), [&](const auto& a, const auto& b) { return away(a) < away(b); });
    const float base = look.ground + kBase - static_cast<float>(look.camera[2]);
    uint32_t count = 0;
    Row(rows[kEyeRow], 0.0f, 0.0f, 0.0f, 0.0f);
    float picked[kStorms][2][4];
    for (const Storms::Storm& storm : storms) {
        if (count == kStorms) break;
        const float distance = static_cast<float>(away(storm));
        // Under one, the client's own weather is the sky; the drawn one gives way to it.
        // But in the eye of a hurricane its wall stands all around.
        const float within = storm.eye > 0.0f ? 1.0f - Storms::Smooth(0.75f, 1.05f, distance / storm.eye) : 0.0f;
        float shown = storm.life * std::min(0.45f + 0.9f * storm.peak, 1.0f) * (0.25f + 0.75f * look.yield)
            * std::max(Storms::Smooth(0.55f, 1.15f, distance / storm.radius), within) * (1.0f - Storms::Smooth(kFar - 1500.0f, kFar, distance - (storm.eye > 0.0f ? storm.radius : 0.0f)));
        // Over desert only the big ones come to anything (Storms::Falls): the rest are not there to see either.
        if (look.dust) shown *= Storms::Smooth(0.35f, 0.75f, storm.peak * storm.life);
        // Under a closed sky the next storm is part of the same grey, not a cloud of its own; an eye has open sky.
        shown *= 1.0f - 0.92f * look.overcast * (1.0f - within);
        if (shown < 0.01f) continue;
        if (storm.eye > 0.0f) Row(rows[kEyeRow], static_cast<float>(storm.x - look.camera[0]), static_cast<float>(storm.y - look.camera[1]), storm.eye, 0.0f);
        Row(picked[count][0], static_cast<float>(storm.x - look.camera[0]), static_cast<float>(storm.y - look.camera[1]), storm.radius, shown);
        // How hard it rains, how deep the cloud is, and its own place in the noise.
        Row(picked[count][1], storm.peak * storm.life * look.yield, 260.0f + 850.0f * storm.peak * storm.life,
            61.0f * Storms::Random(storm.key, 0, 40), 61.0f * Storms::Random(storm.key, 0, 41));
        ++count;
    }
    for (uint32_t n = 0; n < count; ++n) {              // the furthest first
        std::copy_n(picked[count - 1 - n][0], 4, rows[kFirstStorm + 2 * n]);
        std::copy_n(picked[count - 1 - n][1], 4, rows[kFirstStorm + 2 * n + 1]);
    }
    uint32_t alight = 0;
    for (const Lit& bolt : bolts) {
        if (alight == kBolts) break;
        if (bolt.light <= 0.01f) continue;
        float (*to)[4] = &rows[kFirstBolt + alight * (1 + Storms::kJoints)];
        const float x = static_cast<float>(bolt.strike.x - look.camera[0]), y = static_cast<float>(bolt.strike.y - look.camera[1]);
        const float top = base + 60.0f, length = kBase + 60.0f + 80.0f;     // on into the ground, wherever that is
        Row(to[0], x, y, top + 80.0f, bolt.strike.ground ? bolt.light : -bolt.light);
        for (uint32_t n = 0; n < Storms::kJoints; ++n) {
            const Storms::Joint joint = Storms::BoltJoint(bolt.strike.seed, n);
            Row(to[1 + n], x + joint.x * length, y + joint.y * length, top - joint.down * length, joint.light);
        }
        ++alight;
    }
    const float tint[3] = { look.dust ? 1.15f : 1.0f, look.dust ? 0.92f : 1.0f, look.dust ? 0.62f : 1.0f };
    Row(rows[6], look.fog[0], look.fog[1], look.fog[2], static_cast<float>(count));
    Row(rows[7], look.light[0], look.light[1], look.light[2], static_cast<float>(alight));
    Row(rows[8], tint[0], tint[1], tint[2], base);
    return count || alight;
}

// Noise for the clouds: red is random, green the red of the slice above, so that one read gives a volume's two.
inline std::vector<uint32_t> NoiseTexels() {
    std::vector<uint32_t> texels(kNoiseSize * kNoiseSize);
    const auto red = [](uint32_t x, uint32_t y) { return static_cast<uint32_t>(Storms::Random(x % kNoiseSize, y % kNoiseSize, 50) * 255.99f); };
    for (uint32_t y = 0; y < kNoiseSize; ++y)
        for (uint32_t x = 0; x < kNoiseSize; ++x) texels[y * kNoiseSize + x] = 0xFF000000u | red(x, y) << 16 | red(x + 37, y + 17) << 8;
    return texels;
}

}  // namespace StormView

#endif
