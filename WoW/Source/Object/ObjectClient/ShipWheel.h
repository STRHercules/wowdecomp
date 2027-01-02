#pragma once

// Aetheria: a ship's wheel at the helm of the bigger hulls. It is drawn only while someone steers, stands just ahead
// of the helmsman (the model's own origin is where the helmsman stands), and its wheel bone turns with the ship.

#include <cstdint>
#include <vector>
#include "Engine/Source/Model2/M2Model.h"
#include "Engine/Source/Tempest/C44Matrix.h"

namespace ShipWheel {

constexpr uint32_t Model = 1886962;   // Retail 8TR_Zandalari_Ship_SteeringWheel01
constexpr int32_t HandsAnim = 63;     // EmoteUseStanding: both hands forward, working

// Sloops, warships and flagships. Rowboats, canoes and longboats steer without a wheel.
inline bool Has(uint32_t entry) {
    return (entry >= 9610007 && entry <= 9610012) || (entry >= 9610067 && entry <= 9610072) ||
        entry == 9610076 || entry == 9610077;
}

// The vehicle a passenger sits on, from its GUID: true for the helm seat of a hull that carries a wheel.
inline bool AtWheel(uint64_t vehicle, uint8_t seat) {
    return !seat && (vehicle >> 48 & 0xf0f0) == 0xf050 && Has(uint32_t((vehicle >> 24) & 0xffffff));
}

struct Spin {
    CM2Model* model;
    float angle; // radians about the wheel's axle
};
inline std::vector<Spin> g_spins; // rebuilt every tick by the ship extension

// Main thread, after this frame's animation. The wheel (bone 1) has no motion of its own against the stand (bone 0),
// so it is written from the stand every time and never adds up.
inline void ApplyBones(uint32_t frameStamp) {
    const C3Vector hub(0.26f, 0.011f, 1.136f), back(-0.26f, -0.011f, -1.136f), axle(1.0f, 0.0f, 0.0f);
    for (const Spin& spin : g_spins) {
        CM2Model* model = spin.model;
        if (!model->IsLoaded() || !model->m_boneMatrices || model->m_frameStamp != frameStamp || model->GetBoneCount() < 2)
            continue;
        C44Matrix matrix = model->m_boneMatrices[0];
        matrix.Translate(hub);
        matrix = C44Matrix::Rotation(spin.angle, axle, true) * matrix;
        matrix.Translate(back);
        model->m_boneMatrices[1] = matrix;
    }
}

} // namespace ShipWheel
