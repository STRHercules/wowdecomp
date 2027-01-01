#pragma once
#include <cstdint>

struct ShipRig {
    bool active = false;
    float x = 0, y = 0, z = 0, yaw = 0;
    int stance = -1;
};

inline int ShipIndex(uint32_t entry) {
    if (entry >= 9610001 && entry <= 9610012) return int(entry - 9610001);
    if (entry >= 9610060 && entry <= 9610077) return int(entry - 9610060) + 12;
    return -1;
}

// The GM test ship (.seamless ship) has no rig, but sails like the others.
constexpr uint32_t kTestShip = 9610000;
inline bool PlayerShip(uint32_t entry) { return ShipIndex(entry) >= 0 || entry == kTestShip; }

inline ShipRig g_shipRigs[30];

// Set by the Foundation extension: is this point (hull space, yards) over the hull's deck? Keeps a jump aboard.
inline bool (*g_overDeck)(uint32_t entry, float x, float y, float z) = nullptr;

inline ShipRig* HelmRig(uint64_t guid, uint8_t seat) {
    int index = ShipIndex(uint32_t((guid >> 24) & 0xffffff));
    if (seat || index < 0 || (guid >> 48 & 0xf0f0) != 0xf050 || !g_shipRigs[index].active)
        return nullptr;
    return &g_shipRigs[index];
}
