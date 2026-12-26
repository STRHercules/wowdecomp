#ifndef WOW_SOURCE_WORLDCLIENT_GROUNDMIST_H
#define WOW_SOURCE_WORLDCLIENT_GROUNDMIST_H

#include <cmath>
#include <cstdint>
#include <vector>

#include "WoW/Source/WorldClient/Storms.h"

// Not in the original binary. When and where there is mist: morning mist that fills the hollows and lies over water, and
// banks of fog that roll over the land with the wind, by night and in the morning. As the storms (Storms.h), pure
// functions of the map, the hour and the server's clock. HD/HdMist.cpp draws them.
namespace GroundMist {

using Storms::Noise;
using Storms::Random;
using Storms::Smooth;

constexpr double kCell = 1300.0;        // yards; a bank to a cell, and none reaches further than one from its centre
constexpr double kDrift = 2.2;          // yards a second
constexpr double kPeriod = 3000.0;      // seconds from one bank of a cell to the next
constexpr float kShare = 0.62f;

struct Bank {
    double x, y;
    float radius;
    float amount;       // 0..1
};

constexpr float Hour(float hours) { return hours / 24.0f; }

// `day` is the day's fraction (0 midnight). Mist rises before dawn and is gone by the middle of the morning.
inline float Morning(float day) { return Smooth(Hour(4.0f), Hour(5.75f), day) * (1.0f - Smooth(Hour(7.75f), Hour(10.0f), day)); }

// The banks come in the evening, are thickest before dawn, and few are left at noon.
inline float BankHour(float day) {
    const float night = std::max(Smooth(Hour(18.5f), Hour(23.0f), day) * 0.75f, (1.0f - Smooth(Hour(8.5f), Hour(11.5f), day)) * (0.75f + 0.25f * Smooth(Hour(2.0f), Hour(5.0f), day)));
    return std::max(night, 0.14f);
}

// Not every morning has it.
inline float Today(int32_t map, double seconds) { return Smooth(0.22f, 0.60f, Noise(seconds / 30000.0, map * 7.0, 71)); }

// What the air makes of either: dry air none, wind and rain break it up. All 0..1.
inline float Air(float humidity, float wind, float weather) {
    return Smooth(0.20f, 0.55f, humidity) * (1.0f - Smooth(0.35f, 0.80f, wind)) * (1.0f - 0.8f * weather);
}

// The banks within `reach` of a place. foggy: BankHour times Air; the fewer, the lower it is.
inline void Collect(int32_t map, float heading, float foggy, double seconds, double x, double y, double reach, std::vector<Bank>& out) {
    out.clear();
    if (foggy <= 0.0f) return;
    const double vx = std::cos(heading) * kDrift, vy = std::sin(heading) * kDrift, fx = x - vx * seconds, fy = y - vy * seconds;
    const auto cell = [](double at) { return static_cast<int64_t>(std::floor(at / kCell)); };
    for (int64_t cy = cell(fy - reach - kCell); cy <= cell(fy + reach + kCell); ++cy) {
        for (int64_t cx = cell(fx - reach - kCell); cx <= cell(fx + reach + kCell); ++cx) {
            const uint32_t salt = 1000u * static_cast<uint32_t>(map + 1) + 700u;
            const double beat = seconds / kPeriod + Random(cx, cy, salt);
            const int64_t turn = static_cast<int64_t>(std::floor(beat)), key = cx * 73856093 ^ cy * 19349663;
            const float age = static_cast<float>(beat - std::floor(beat));
            if (Random(key, turn, salt + 1) >= kShare) continue;
            Bank bank;
            bank.x = (static_cast<double>(cx) + Random(key, turn, salt + 2)) * kCell + vx * seconds;
            bank.y = (static_cast<double>(cy) + Random(key, turn, salt + 3)) * kCell + vy * seconds;
            bank.radius = 230.0f + 330.0f * Random(key, turn, salt + 4);
            const float hardy = 0.65f * Random(key, turn, salt + 5);
            bank.amount = Smooth(0.0f, 0.2f, age) * (1.0f - Smooth(0.8f, 1.0f, age)) * Smooth(hardy, hardy + 0.25f, foggy);
            if (bank.amount > 0.0f && std::hypot(bank.x - x, bank.y - y) < reach + bank.radius) out.push_back(bank);
        }
    }
}

// How deep in the banks a place is, 0..1.
inline float At(const std::vector<Bank>& banks, double x, double y) {
    float most = 0.0f;
    for (const Bank& bank : banks) most = std::max(most, bank.amount * (1.0f - Smooth(0.72f, 1.0f, static_cast<float>(std::hypot(bank.x - x, bank.y - y)) / bank.radius)));
    return most;
}

}  // namespace GroundMist

#endif
