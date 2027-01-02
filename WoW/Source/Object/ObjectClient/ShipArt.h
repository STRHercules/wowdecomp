#pragma once
#include "ShipRig.h"
#include "Engine/Source/Tempest/C44Matrix.h"

// Native art to transport space, before applying the ship's world yaw.
// Matches tools/ship_fleet.py. Offsets are already in yards.
inline C44Matrix ShipArt(uint32_t entry) {
    C44Matrix frame;
    frame.Identity();
    switch (entry) {
    case 9610056: // Redwake Privateer, the same art
    case 9610011: frame.RotateAroundZ(3.141592654f); break;
    case 9610061: frame.d2 = 0.60f; break;
    case 9610062: frame.RotateAroundZ(1.570796327f); break;
    case 9610064: frame.d2 = 0.35f; break;
    case 9610065: frame.d2 = 0.60f; break;
    case 9610066: frame.d0 = 15.00f; frame.d2 = 1.65f; break;
    case 9610067: frame.d2 = 0.50f; break;
    case 9610059: // Horde Patrol Ship, the same art
    case 9610069: frame.RotateAroundZ(1.570796327f); break;
    case 9610058: // Alliance Patrol Ship, the same art
    case 9610070: frame.RotateAroundZ(3.141592654f); break;
    case 9610071: frame.RotateAroundZ(3.141592654f); break;
    case 9610073: frame.d2 = 1.05f; break;
    case 9610074: frame.RotateAroundZ(1.570796327f); frame.d2 = 1.10f; break;
    case 9610075: frame.d2 = 0.88f; break;
    case 9610076: frame.RotateAroundZ(3.141592654f); break;
    case 9610072: frame.RotateAroundZ(3.141592654f); break;
    }
    return frame;
}
