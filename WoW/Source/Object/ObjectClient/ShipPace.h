#pragma once

// Aetheria: other captains' ships gather and lose way gradually too (InputControl.cpp, ShipDrive), but movement messages
// carry no speed. At the server's full speed they would run ahead between messages and be pulled back by each one. So
// their speed is measured from the places the messages give.

#include <cmath>
#include <cstdint>
#include <unordered_map>

namespace ShipPace {

struct Pace {
    float x = 0.0f, y = 0.0f;
    uint32_t ms = 0;
    bool forward = false;
    float speed = 0.0f, goal = 0.0f, written = -1.0f; // measured; the server's; what we set
};

constexpr float kCreep = 1.5f; // how a ship starts (ShipDrive)

// A message places the ship at x, y at time ms. Returns the run speed to draw it at until the next one.
inline float Next(Pace& p, float x, float y, uint32_t ms, bool forward, float run) {
    const bool starts = forward && !p.forward;
    p.forward = forward;
    if (p.written < 0.0f || std::fabs(run - p.written) > 0.001f)
        p.goal = run; // first seen, or the server changed it
    const float dt = static_cast<int32_t>(ms - p.ms) * 0.001f;
    float next = run;
    if (!forward) {
        next = p.goal;
        p.speed = 0.0f;
    } else if (starts) {
        next = p.speed = p.goal < kCreep ? p.goal : kCreep;
    } else if (p.ms && dt > 0.0f && dt < 0.2f) {
        return p.written = run; // too close together to measure; keep the older place
    } else if (p.ms && dt > 0.0f && dt < 3.0f) {
        const float dx = x - p.x, dy = y - p.y;
        float speed = std::sqrt(dx * dx + dy * dy) / dt;
        speed = speed < p.goal ? speed : p.goal;
        next = speed + (speed - p.speed); // it goes on gaining or losing as it did
        next = next < 0.0f ? 0.0f : (next < p.goal ? next : p.goal);
        p.speed = speed;
    } else {
        next = p.speed = p.goal;
    }
    p.x = x;
    p.y = y;
    p.ms = ms;
    return p.written = next;
}

inline std::unordered_map<uint64_t, Pace> g_paces;

} // namespace ShipPace
