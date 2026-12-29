#pragma once
// Free camera of the inn: a sphere that slides along triangles and stays inside a set of boxes (the inn's indoor rooms).
// Pure logic, no engine types, so tests/InnCollideTest.cpp runs it alone. Everything is in WMO-local yards.

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <vector>

namespace InnCollide {

struct V { float x = 0.0f, y = 0.0f, z = 0.0f; };
inline V operator+(V a, V b) { return { a.x + b.x, a.y + b.y, a.z + b.z }; }
inline V operator-(V a, V b) { return { a.x - b.x, a.y - b.y, a.z - b.z }; }
inline V operator*(V a, float s) { return { a.x * s, a.y * s, a.z * s }; }
inline float Dot(V a, V b) { return a.x * b.x + a.y * b.y + a.z * b.z; }
inline V Cross(V a, V b) { return { a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x }; }
inline float Length(V a) { return std::sqrt(Dot(a, a)); }

struct Box { V mn, mx; };
struct Tri { V a, b, c; Box box; };
struct World { std::vector<Tri> tris; std::vector<Box> rooms; };

inline Tri MakeTri(V a, V b, V c) {
    return { a, b, c, { { std::min({ a.x, b.x, c.x }), std::min({ a.y, b.y, c.y }), std::min({ a.z, b.z, c.z }) },
                        { std::max({ a.x, b.x, c.x }), std::max({ a.y, b.y, c.y }), std::max({ a.z, b.z, c.z }) } } };
}

inline bool Overlap(const Box& a, const Box& b) {
    return a.mn.x <= b.mx.x && a.mx.x >= b.mn.x && a.mn.y <= b.mx.y && a.mx.y >= b.mn.y && a.mn.z <= b.mx.z && a.mx.z >= b.mn.z;
}

// Box around the way from a to b, grown by r.
inline Box Around(V a, V b, float r) {
    return { { std::min(a.x, b.x) - r, std::min(a.y, b.y) - r, std::min(a.z, b.z) - r },
             { std::max(a.x, b.x) + r, std::max(a.y, b.y) + r, std::max(a.z, b.z) + r } };
}

inline bool InRooms(const World& w, V p) {
    if (w.rooms.empty()) return true;
    for (const Box& r : w.rooms) if (Overlap(r, { p, p })) return true;
    return false;
}

// Closest point of a triangle to p (Ericson, Real-Time Collision Detection 5.1.5).
inline V Closest(const Tri& t, V p) {
    const V ab = t.b - t.a, ac = t.c - t.a, ap = p - t.a;
    const float d1 = Dot(ab, ap), d2 = Dot(ac, ap);
    if (d1 <= 0.0f && d2 <= 0.0f) return t.a;
    const V bp = p - t.b;
    const float d3 = Dot(ab, bp), d4 = Dot(ac, bp);
    if (d3 >= 0.0f && d4 <= d3) return t.b;
    const float vc = d1 * d4 - d3 * d2;
    if (vc <= 0.0f && d1 >= 0.0f && d3 <= 0.0f) return t.a + ab * (d1 - d3 > 0.0f ? d1 / (d1 - d3) : 0.0f);
    const V cp = p - t.c;
    const float d5 = Dot(ab, cp), d6 = Dot(ac, cp);
    if (d6 >= 0.0f && d5 <= d6) return t.c;
    const float vb = d5 * d2 - d1 * d6;
    if (vb <= 0.0f && d2 >= 0.0f && d6 <= 0.0f) return t.a + ac * (d2 - d6 > 0.0f ? d2 / (d2 - d6) : 0.0f);
    const float va = d3 * d6 - d5 * d4, e1 = d4 - d3, e2 = d5 - d6;
    if (va <= 0.0f && e1 >= 0.0f && e2 >= 0.0f) return t.b + (t.c - t.b) * (e1 + e2 > 0.0f ? e1 / (e1 + e2) : 0.0f);
    const float sum = va + vb + vc;
    if (sum <= 0.0f) return t.a;     // no area
    return t.a + ab * (vb / sum) + ac * (vc / sum);
}

// Moves the sphere from `from` by `move`, sliding along what it touches. Steps are shorter than the radius, so nothing thin is skipped.
inline V Move(const World& w, V from, V move, float radius) {
    const float length = Length(move);
    if (!(length > 1e-6f) || !std::isfinite(length) || !(radius > 0.0f)) return from;
    std::vector<const Tri*> close;
    const Box reach = Around(from, from + move, radius * 2.0f + length);
    for (const Tri& t : w.tris) if (Overlap(t.box, reach)) close.push_back(&t);
    const int steps = std::max(1, static_cast<int>(std::ceil(length / (radius * 0.4f))));
    const V step = move * (1.0f / static_cast<float>(steps));
    V at = from;
    for (int s = 0; s < steps; s++) {
        V next = at + step;
        bool touching = false;
        for (int pass = 0; pass < 6; pass++) {
            touching = false;
            for (const Tri* t : close) {
                if (!Overlap(t->box, Around(next, next, radius))) continue;
                const V away = next - Closest(*t, next);
                const float distance = Length(away);
                if (distance >= radius || distance < 1e-6f) continue;
                next = next + away * ((radius - distance) / distance);
                if (radius - distance > radius * 0.02f) touching = true;
            }
            if (!touching) break;
        }
        // Wedged into a corner tighter than the sphere, or out of the rooms (an open door): stay.
        if (touching || Length(next - at) > radius || (!InRooms(w, next) && InRooms(w, at))) break;
        at = next;
    }
    return at;
}

// Part of the way a -> b (0..1) that is free of the first `count` triangles; 1 = nothing in between.
inline float FreePart(const World& w, V a, V b, size_t count = static_cast<size_t>(-1)) {
    const Box way = Around(a, b, 0.0f);
    const V d = b - a;
    float free = 1.0f;
    for (size_t i = 0; i < w.tris.size() && i < count; i++) {
        const Tri& t = w.tris[i];
        if (!Overlap(t.box, way)) continue;
        const V e1 = t.b - t.a, e2 = t.c - t.a, h = Cross(d, e2);
        const float det = Dot(e1, h);
        if (std::fabs(det) < 1e-9f) continue;
        const V s = a - t.a, q = Cross(s, e1);
        const float u = Dot(s, h) / det, v = Dot(d, q) / det, f = Dot(e2, q) / det;
        if (u >= 0.0f && v >= 0.0f && u + v <= 1.0f && f >= 0.0f && f < free) free = f;
    }
    return free;
}

}
