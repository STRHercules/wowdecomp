#pragma once

#include <cmath>
#include "Engine/Source/Tempest/C44Matrix.h"
#include "WoW/Source/Object/ObjectClient/ShipRig.h"
#include "WoW/Source/Object/ObjectClient/Unit_C.h"
#include "WoW/Source/WorldClient/HD/SeaSwell.h"

namespace ShipShot {
inline bool Mounted(uint32_t entry) { return entry >= 9610020 && entry <= 9610025; }
inline bool Pirate(uint32_t entry) { return entry >= 9610050 && entry <= 9610057; }
inline bool Hull(uint32_t entry) { return Pirate(entry) || PlayerShip(entry); }
inline bool Projectile(uint32_t spell) {
    return spell == 962012 || spell == 962015 || spell == 962017 || spell == 962018 || spell == 962020;
}

// Where a point on the hull is drawn while the sea moves it.
inline C3Vector Drawn(CGObject_C* hull, C3Vector p) {
    C44Matrix swell;
    return SeaSwell::Find(hull->m_obj->m_guid.m_guid, swell) ? p * swell : p;
}

// The unit's collision height includes the mast. Track the hull above the water instead.
inline C3Vector Impact(CGObject_C* hull) {
    C3Vector p = hull->GetPosition();
    p.z += 1.5f;
    return Drawn(hull, p);
}

// Measured barrel tips in ship-local yards. The Blackwater ship uses the Pirate mesh
// at a different scale and facing. No seats or additional cannon models for these ports.
inline bool Battery(uint32_t id) { return id == 9610008 || id == 9610011 || id == 9610071; }

inline C3Vector LocalTarget(CGUnit_C* ship, CGObject_C* target) {
    C3Vector delta = target->GetPosition() - ship->GetPosition();
    float c = std::cos(ship->GetFacing()), s = std::sin(ship->GetFacing());
    return C3Vector(delta.x*c + delta.y*s, delta.y*c - delta.x*s, 0);
}

inline C3Vector Start(CGUnit_C* caster, CGObject_C* target) {
    uint32_t id = caster->m_obj->m_entryID;
    if (Mounted(id)) return caster->GetAttachmentPosition(20, nullptr);
    // Pirate frigates use the same geometry as the corresponding player hulls.
    if (id == 9610055) id = 9610008;
    if (id == 9610056) id = 9610011;
    if (!target || (!Battery(id) && id != 9610051)) return Impact(caster);

    struct Port { float x, left, right, z; };
    static constexpr Port forsaken[] = {{-0.2f,9.1f,13.4f,4.05f},{9.2f,11.3f,13.1f,4.05f},{18.6f,10.2f,13.6f,4.05f}};
    static constexpr Port alliance[] = {{-3.46f,8.3f,8.3f,2.65f},{-0.3f,8.2f,8.3f,2.61f},
        {2.87f,8,8,2.6f},{5.82f,7.8f,7.8f,2.63f}};
    static constexpr Port pirate[] = {{-11.4f,8.8f,8.4f,1.4f},{-3.5f,9.6f,9.6f,1.56f},
        {1.5f,9.65f,9.65f,2.49f},{5.73f,10.5f,10.5f,2.39f}};
    C3Vector p = LocalTarget(caster, target);
    float scale = id == 9610051 ? -0.55f / 0.72f : 1.0f;
    auto nearest = [&](auto const& ports) {
        auto* best = &ports[0];
        for (auto const& port : ports)
            if (std::fabs(port.x*scale - p.x) < std::fabs(best->x*scale - p.x)) best = &port;
        float y = p.y * scale > 0 ? best->left : -best->right;
        return Drawn(caster, C3Vector(best->x*scale, y*scale, best->z*std::fabs(scale)) * caster->GetMatrix());
    };
    return id == 9610008 ? nearest(forsaken) : id == 9610011 ? nearest(alliance) : nearest(pirate);
}
}
