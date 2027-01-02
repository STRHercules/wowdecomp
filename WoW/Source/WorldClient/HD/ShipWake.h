#pragma once

// Aetheria: the ships' wakes. Each ship leaves points on the water where it sailed; foam is painted from those points
// into a small map around the camera, which the water shader reads (HdWaterShaders.h). So a wake bends through a turn,
// and old foam stays where it was laid, spreads and fades. No engine types here: it is also timed and drawn offline.

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <map>
#include <vector>

namespace ShipWake {

constexpr int kSize = 384;          // texels
constexpr float kTexel = 1.0f;      // yards, so the map covers 384 yards
constexpr float kArmLife = 7.0f;    // seconds the two bow waves last

struct Point {
    float x, y;        // stern
    float bx, by;      // bow
    float nx, ny;      // unit vector to the ship's left when it passed
    float power;       // 0..1
    float speed;       // yards a second
    float beam;        // half width, yards
    uint32_t born;     // ms
    bool broken;       // not joined to the point before it
};

struct Trail {
    std::vector<Point> points; // oldest first; the last one follows the ship until the next is laid
};

inline std::map<uint64_t, Trail>& Trails() {
    static std::map<uint64_t, Trail> s;
    return s;
}

inline float Life(float power) { return 7.0f + 9.0f * power; }

// Called for each drawn ship, every frame.
inline void Record(uint64_t ship, Point p) {
    std::vector<Point>& points = Trails()[ship].points;
    p.broken = false;
    if (!points.empty()) {
        const float dx = p.x - points.back().x, dy = p.y - points.back().y;
        if (dx * dx + dy * dy > 1600.0f) points.clear(); // a teleport or a map crossing
    }
    if (points.size() < 2) {
        points.push_back(p);
        return;
    }
    const Point& laid = points[points.size() - 2];
    const float dx = p.x - laid.x, dy = p.y - laid.y;
    if (dx * dx + dy * dy > 49.0f || p.born - laid.born > 600)
        points.push_back(p);
    else
        points.back() = p;
}

inline void Forget(uint32_t now) {
    for (auto it = Trails().begin(); it != Trails().end();) {
        std::vector<Point>& points = it->second.points;
        size_t old = 0;
        while (old < points.size() && (now - points[old].born) * 0.001f > Life(points[old].power)) ++old;
        points.erase(points.begin(), points.begin() + old);
        if (points.empty()) it = Trails().erase(it);
        else ++it;
    }
}

struct Map {
    float originX = 0.0f, originY = 0.0f; // the world position of texel (0, 0)'s corner
    std::vector<uint32_t> texels;         // BGRA8: red churned water, green bow waves
    bool any = false;
};

// One soft-edged stroke from a to b; width and strength change evenly along it. Keeps the brightest.
inline void Stroke(Map& map, int shift, float ax, float ay, float bx, float by, float wa, float wb, float sa, float sb) {
    if (sa <= 0.01f && sb <= 0.01f) return;
    const float reach = std::max(wa, wb);
    const int x0 = std::max(0, int((std::min(ax, bx) - reach - map.originX) / kTexel));
    const int x1 = std::min(kSize - 1, int((std::max(ax, bx) + reach - map.originX) / kTexel));
    const int y0 = std::max(0, int((std::min(ay, by) - reach - map.originY) / kTexel));
    const int y1 = std::min(kSize - 1, int((std::max(ay, by) + reach - map.originY) / kTexel));
    if (x0 > x1 || y0 > y1) return;
    const float dx = bx - ax, dy = by - ay, length = dx * dx + dy * dy;
    const float inverse = length > 0.0001f ? 1.0f / length : 0.0f;
    for (int j = y0; j <= y1; ++j) {
        const float py = map.originY + (j + 0.5f) * kTexel - ay;
        for (int i = x0; i <= x1; ++i) {
            const float px = map.originX + (i + 0.5f) * kTexel - ax;
            const float t = std::min(1.0f, std::max(0.0f, (px * dx + py * dy) * inverse));
            const float ex = px - dx * t, ey = py - dy * t;
            const float width = wa + (wb - wa) * t;
            const float far2 = ex * ex + ey * ey;
            if (far2 >= width * width) continue;
            const float edge = 1.0f - far2 / (width * width);
            const uint32_t value = uint32_t((sa + (sb - sa) * t) * edge * (2.0f - edge) * 255.0f + 0.5f);
            uint32_t& texel = map.texels[size_t(j) * kSize + i];
            if (value > ((texel >> shift) & 255u)) {
                texel = (texel & ~(255u << shift)) | (std::min(value, 255u) << shift);
                map.any = true;
            }
        }
    }
}

// The last segments of a trail follow the ship, so they are painted every frame over a copy of the rest.
constexpr size_t kHead = 3;

// Paints trails into the map. With heads false: clears it, centres it near (cx, cy) and paints all but the newest
// two segments. With heads true: adds the newest kHead segments to it.
inline void Paint(Map& map, float cx, float cy, uint32_t now, bool heads) {
    if (!heads) {
    map.originX = std::floor(cx / kTexel) * kTexel - kSize / 2 * kTexel;
    map.originY = std::floor(cy / kTexel) * kTexel - kSize / 2 * kTexel;
    map.texels.assign(size_t(kSize) * kSize, 0xff000000u);
    map.any = false;
    }
    for (const auto& item : Trails()) {
        const std::vector<Point>& points = item.second.points;
        const size_t from = heads && points.size() > kHead ? points.size() - kHead : 1;
        const size_t to = heads ? points.size() : (points.size() > kHead - 1 ? points.size() - (kHead - 1) : 0);
        for (size_t n = from; n < to; ++n) {
            const Point& a = points[n - 1];
            const Point& b = points[n];
            const float ageA = (now - a.born) * 0.001f, ageB = (now - b.born) * 0.001f;
            // Churned water along the stern's path: it widens and thins as it ages.
            const auto churn = [&](const Point& p, float age, float& width, float& strength) {
                const float left = std::max(0.0f, 1.0f - age / Life(p.power));
                width = std::max(1.2f, p.beam * 0.8f + 1.1f * age);
                strength = p.power * left * std::sqrt(left);
            };
            float wa, wb, sa, sb;
            churn(a, ageA, wa, sa);
            churn(b, ageB, wb, sb);
            Stroke(map, 16, a.x, a.y, b.x, b.y, wa, wb, sa, sb);
            for (float side : { -1.0f, 1.0f }) {
                // The bow waves leave the hull and travel outward at about a third of the ship's speed.
                const float oa = side * (a.beam * 0.9f + 0.32f * a.speed * ageA);
                const float ob = side * (b.beam * 0.9f + 0.32f * b.speed * ageB);
                sa = a.power * std::max(0.0f, 1.0f - ageA / kArmLife);
                sb = b.power * std::max(0.0f, 1.0f - ageB / kArmLife);
                Stroke(map, 8, a.bx + a.nx * oa, a.by + a.ny * oa, b.bx + b.nx * ob, b.by + b.ny * ob,
                    1.7f + 0.55f * ageA, 1.7f + 0.55f * ageB, sa, sb);
            }
        }
    }
}

} // namespace ShipWake
