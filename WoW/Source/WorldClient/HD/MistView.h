#ifndef WOW_SOURCE_WORLDCLIENT_HD_MISTVIEW_H
#define WOW_SOURCE_WORLDCLIENT_HD_MISTVIEW_H

#include <algorithm>
#include <cmath>
#include <vector>

#include "WoW/Source/WorldClient/HD/StormView.h"
#include "WoW/Source/WorldClient/GroundMist.h"

// Not in the original binary. What Shaders/Mist.frag is given. No client types: Tools/VulkanTests draws with it too.
namespace MistView {

using StormView::Row;

constexpr uint32_t kBanks = 6;              // drawn at once, the nearest
constexpr uint32_t kFirstBank = 11;
constexpr uint32_t kRows = kFirstBank + kBanks;
constexpr float kFar = 620.0f;              // yards; as the shader's

struct Look {
    double camera[3];
    float fog[3], light[3], sun[3];         // colours; the way to the sun
    float mist;                             // 0..1
    float haze;                             // of the whole air, a yard
    float clear;                            // yards around the camera without any
    float top;                              // the highest land
    float span;                             // HdLand's
    double drift[2];                        // how far the wind has carried the air
};

// Rows 6 and on. False: nothing to draw.
inline bool Fill(const Look& look, std::vector<GroundMist::Bank> banks, float rows[kRows][4]) {
    const auto edge = [&](const GroundMist::Bank& bank) { return std::hypot(bank.x - look.camera[0], bank.y - look.camera[1]) - bank.radius; };
    banks.erase(std::remove_if(banks.begin(), banks.end(), [&](const GroundMist::Bank& bank) { return bank.amount < 0.01f || edge(bank) > kFar; }), banks.end());
    std::sort(banks.begin(), banks.end(), [&](const auto& a, const auto& b) { return edge(a) < edge(b); });
    if (banks.size() > kBanks) banks.resize(kBanks);
    if (banks.empty() && look.mist < 0.01f && look.haze < 1.0e-5f) return false;
    // The noise repeats, so what is taken off the drift there does not show.
    const auto wrap = [](double v) { return static_cast<float>(std::fmod(v, 46.0 * 14.0 * 256.0)); };
    Row(rows[6], look.fog[0], look.fog[1], look.fog[2], look.mist);
    Row(rows[7], look.light[0], look.light[1], look.light[2], look.haze);
    Row(rows[8], look.sun[0], look.sun[1], look.sun[2], static_cast<float>(banks.size()));
    Row(rows[9], static_cast<float>(look.camera[0]), static_cast<float>(look.camera[1]), static_cast<float>(look.camera[2]), look.span);
    Row(rows[10], wrap(look.drift[0]), wrap(look.drift[1]), look.top + (look.haze > 1.0e-5f ? 230.0f : banks.empty() ? 35.0f : 55.0f), look.clear);
    for (size_t n = 0; n < banks.size(); ++n) Row(rows[kFirstBank + n], static_cast<float>(banks[n].x - look.camera[0]), static_cast<float>(banks[n].y - look.camera[1]), banks[n].radius, banks[n].amount);
    return true;
}

}  // namespace MistView

#endif
