#pragma once

// Aetheria: ship motion on the open sea, drawn only. A player or pirate hull, and everything drawn on it, rides the swell
// of SeaSwell.h (rise, pitch, roll) and leans into turns. Positions, collision, movement and the server never see it.
// Switches: shipSwell, seaSwell, shipSwellScale (SeaSwell.h). Include from Unit_C.cpp only, after its includes.

#include <cmath>
#include <cstring>
#include <unordered_map>
#include <vector>
#include "Extensions/Foundation/src/ShipSurfaces.h"
#include "WoW/Source/Object/ObjectClient/ShipRig.h"
#include "WoW/Source/WorldClient/HD/SeaSwell.h"
#include "WoW/Source/WorldClient/HD/ShipWake.h"

namespace ShipSwell {

struct Motion {
    uint32_t frameMs = 0;
    bool seen = false, moving = false;
    float lean = 0.0f, x = 0.0f, y = 0.0f, facing = 0.0f;
    float speed = 0.0f; // yards a second ahead, eased: for its white water
    // The hull's own weight: where it is (height, pitch, roll) and how fast each is changing.
    float pose[3] = {}, rate[3] = {};
    float lift = 0.0f;  // extra height that keeps a crest from standing far over the hull
    bool floating = false;
    C44Matrix delta;
};

// The GM test ship wears the Vrykul Longboat's model, so it has that deck.
constexpr uint32_t kLongboat = 9610004;

inline bool Hull(uint32_t entry) {
    return PlayerShip(entry) || (entry >= 9610050 && entry <= 9610059);
}

using SeaSwell::Clamp;

constexpr float kNoHeight = 1000.0f; // a deck point made up to fill a gap

struct DeckPoint {
    float x, y, z; // hull space, yards
};

// The hull's deck floor, one lowest point per 2 yard cell, from the same mesh that keeps players aboard. Empty for a
// hull without one.
inline const std::vector<DeckPoint>& Deck(uint32_t entry) {
    static std::unordered_map<uint32_t, std::vector<DeckPoint>> s_decks;
    const auto found = s_decks.find(entry);
    if (found != s_decks.end())
        return found->second;
    std::unordered_map<uint32_t, DeckPoint> cells;
    auto add = [&cells](float x, float y, float z) {
        const uint32_t cell = (static_cast<uint32_t>(static_cast<int>(std::floor(x * 0.5f)) + 1000) << 16) |
            static_cast<uint32_t>(static_cast<int>(std::floor(y * 0.5f)) + 1000);
        const auto it = cells.find(cell);
        if (it == cells.end() || z < it->second.z)
            cells[cell] = { x, y, z };
    };
    const ShipSurfaceData mesh = ShipSurface(entry == kTestShip ? kLongboat : entry);
    for (size_t i = 0; i < mesh.count; ++i) {
        const short* f = mesh.faces[i];
        for (int a = 0; a < 3; ++a) {
            const int b = (a + 1) % 3;
            add(f[a * 3] * 0.01f, f[a * 3 + 1] * 0.01f, f[a * 3 + 2] * 0.01f);
            add((f[a * 3] + f[b * 3]) * 0.005f, (f[a * 3 + 1] + f[b * 3 + 1]) * 0.005f,
                (f[a * 3 + 2] + f[b * 3 + 2]) * 0.005f);
        }
        add((f[0] + f[3] + f[6]) / 300.0f, (f[1] + f[4] + f[7]) / 300.0f, (f[2] + f[5] + f[8]) / 300.0f);
    }
    std::vector<DeckPoint>& deck = s_decks[entry];
    for (const auto& cell : cells)
        deck.push_back(cell.second);
    // Large faces leave holes between those points, and a wave through a hole washes over the floor: fill every
    // 2 yard strip from one side of the deck to the other.
    std::unordered_map<int, std::pair<float, float>> strips;
    for (const DeckPoint& d : deck) {
        const auto it = strips.emplace(static_cast<int>(std::floor(d.x * 0.5f)), std::make_pair(d.y, d.y)).first;
        it->second.first = d.y < it->second.first ? d.y : it->second.first;
        it->second.second = d.y > it->second.second ? d.y : it->second.second;
    }
    for (const auto& strip : strips)
        for (float y = strip.second.first; y <= strip.second.second; y += 1.0f)
            deck.push_back({ strip.first * 2.0f + 1.0f, y, kNoHeight });
    return deck;
}

// Where waves could wash the deck: its half width at evenly spaced stations from stern to bow. Water never stands much
// more than a yard and a half up a hull (Delta), so higher parts, such as gun platforms outside the hull, do not count.
constexpr float kWashed = 2.7f;
inline const SeaSwell::HullShape& Shape(uint32_t entry, const std::vector<DeckPoint>& deck) {
    static std::unordered_map<uint32_t, SeaSwell::HullShape> s_shapes;
    const auto found = s_shapes.find(entry);
    if (found != s_shapes.end())
        return found->second;
    SeaSwell::HullShape& shape = s_shapes[entry];
    float x0 = 1e9f, x1 = -1e9f, y0 = 1e9f, y1 = -1e9f;
    for (const DeckPoint& d : deck) {
        x0 = d.x < x0 ? d.x : x0;
        x1 = d.x > x1 ? d.x : x1;
        if (d.z > kWashed)
            continue;
        y0 = d.y < y0 ? d.y : y0;
        y1 = d.y > y1 ? d.y : y1;
    }
    if (x1 - x0 < 1.0f)
        return shape;
    if (y1 < y0) { // every deck rides too high to be washed: no cut-out, but the hull still makes white water
        for (const DeckPoint& d : deck) {
            y0 = d.y < y0 ? d.y : y0;
            y1 = d.y > y1 ? d.y : y1;
        }
    }
    const float step = (x1 - x0) / (SeaSwell::kHullStations - 1);
    const ShipSurfaceData mesh = ShipSurface(entry == kTestShip ? kLongboat : entry);
    for (int i = 0; i < SeaSwell::kHullStations; ++i) {
        float lo = 1e9f, hi = -1e9f;
        // Exactly across the deck at this station: where the hull tapers, the points around it are too wide, and the sea
        // would be cut away beside the hull.
        const float x = x0 + step * i;
        for (size_t n = 0; n < mesh.count; ++n) {
            for (int a = 0; a < 3; ++a) {
                const short* p = mesh.faces[n] + a * 3;
                const short* q = mesh.faces[n] + (a + 1) % 3 * 3;
                const float px = p[0] * 0.01f, qx = q[0] * 0.01f;
                if ((px - x) * (qx - x) > 0.0f || px == qx)
                    continue;
                const float t = (x - px) / (qx - px);
                if ((p[2] + (q[2] - p[2]) * t) * 0.01f > kWashed)
                    continue;
                const float y = (p[1] + (q[1] - p[1]) * t) * 0.01f;
                lo = y < lo ? y : lo;
                hi = y > hi ? y : hi;
            }
        }
        const bool gap = hi - lo < 1.0f; // between two deck pieces: the points around it
        for (const DeckPoint& d : deck) {
            if (gap && d.z <= kWashed && std::fabs(d.x - (x0 + step * i)) <= step * 0.5f) {
                lo = d.y < lo ? d.y : lo;
                hi = d.y > hi ? d.y : hi;
            }
        }
        shape.half[i] = hi > lo ? Clamp((hi - lo) * 0.5f - 0.3f, 0.0f, 20.0f) : 0.0f;
    }
    for (int i : { 0, SeaSwell::kHullStations - 1 }) // bow and stern round off past the last deck piece
        shape.half[i] *= 0.5f;
    shape.span[0] = x0;
    shape.span[1] = 1.0f / step;
    shape.span[2] = (y0 + y1) * 0.5f;
    shape.span[3] = 1.0f;
    // The hull's half width at the water, for its white water: amidships, or the whole deck's where that rides high.
    shape.plane[3] = shape.half[5] > 1.0f ? shape.half[5] : Clamp((y1 - y0) * 0.5f, 1.0f, 20.0f);
    return shape;
}

// World-space transform to put after a model's own world transform. False: draw it level.
inline bool Delta(CGUnit_C* ship, C44Matrix& out) {
    if (!SeaSwell::ShipsOn())
        return false;
    SeaSwell::Update();

    static std::unordered_map<uint64_t, Motion> s_ships;
    Motion& m = s_ships[ship->m_obj->m_guid.m_guid];
    const uint32_t now = FrameTime::s_curTimeMs;

    if (!m.seen || m.frameMs != now) {
        const C3Vector p = ship->GetPosition();
        const float facing = ship->GetRenderFacing();
        float dt = m.seen ? static_cast<int32_t>(now - m.frameMs) * 0.001f : 0.0f;
        if (dt < 0.0f || dt > 0.5f) { // out of view for a while, or a map change
            m.seen = m.floating = false;
            m.lean = dt = m.speed = 0.0f;
        }

        float wantLean = 0.0f;
        if (dt > 0.001f) {
            float ahead = ((p.x - m.x) * std::cos(facing) + (p.y - m.y) * std::sin(facing)) / dt;
            ahead = ahead > 60.0f || ahead < -60.0f ? m.speed : (ahead > 0.0f ? ahead : 0.0f); // a map crossing; astern
            m.speed += (ahead - m.speed) * Clamp(dt * 1.2f, 0.0f, 1.0f);
            float turn = std::remainder(facing - m.facing, 6.2831853f) / dt; // + = turning left
            float speed = std::sqrt((p.x - m.x) * (p.x - m.x) + (p.y - m.y) * (p.y - m.y)) / dt;
            // Positive roll raises the left side, so a left turn (lean left) is negative. About 6 degrees at most.
            wantLean = -Clamp(turn / 1.2f, -1.0f, 1.0f) * Clamp(speed / 12.0f, 0.0f, 1.0f) * 0.10f;
        }
        m.lean += (wantLean - m.lean) * Clamp(dt * 1.5f, 0.0f, 1.0f);
        m.x = p.x;
        m.y = p.y;
        m.facing = facing;
        m.frameMs = now;
        m.seen = true;

        const std::vector<DeckPoint>* deck = &Deck(ship->m_obj->m_entryID);
        std::vector<DeckPoint> box;
        if (deck->empty()) { // no deck mesh: a plain box the size of the model
            float length = 16.0f, beam = 5.0f; // not its bounding sphere: the mast would make the hull twice as long
            if (CM2Model* hull = ship->GetObjectModel()) {
                if (hull->IsLoaded(0, 0)) {
                    const CAaBox size = hull->GetBoundingBox();
                    length = Clamp(size.t.x - size.b.x, 5.0f, 56.0f);
                    beam = Clamp(size.t.y - size.b.y, 2.0f, length * 0.35f);
                }
            }
            for (int i = -4; i <= 4; ++i)
                for (int j = -1; j <= 1; ++j)
                    box.push_back({ length * 0.1f * i, beam * 0.4f * j, 0.3f });
            deck = &box;
        }

        // The hull follows the water under its whole deck: the average height, and the tilt that fits it best.
        const float fx = std::cos(facing), fy = std::sin(facing);
        // A tilted hull covers less water: its deck points as seen from above.
        const float shortX = m.floating ? std::cos(m.pose[1]) : 1.0f, shortY = m.floating ? std::cos(m.pose[2]) : 1.0f;
        static thread_local std::vector<DeckPoint> s_over;
        s_over.clear();
        for (const DeckPoint& d : *deck)
            s_over.push_back({ d.x * shortX, d.y * shortY, d.z });
        static thread_local std::vector<float> s_water;
        s_water.clear();
        float mx = 0.0f, my = 0.0f, mean = 0.0f;
        for (const DeckPoint& d : s_over) {
            s_water.push_back(SeaSwell::Height(p.x + fx * d.x - fy * d.y, p.y + fy * d.x + fx * d.y));
            mx += d.x;
            my += d.y;
            mean += s_water.back();
        }
        const float count = static_cast<float>(s_over.size());
        mx /= count;
        my /= count;
        mean /= count;
        float xx = 0.0f, yy = 0.0f, xh = 0.0f, yh = 0.0f;
        for (size_t i = 0; i < s_over.size(); ++i) {
            const float dx = s_over[i].x - mx, dy = s_over[i].y - my, dh = s_water[i] - mean;
            xx += dx * dx;
            yy += dy * dy;
            xh += dx * dh;
            yh += dy * dh;
        }
        const float open = SeaSwell::Get().sea * SeaSwell::Fade(p.x, p.y);
        // A positive turn about Y puts the bow down. Small waves tilt it in full; a hurricane's ease off toward about
        // 46 degrees of pitch and 37 of roll, so that it lies along the wave and never goes over.
        constexpr float kPitch = 0.80f, kRoll = 0.65f;
        const float wantPitch = -kPitch * std::tanh(1.15f * std::atan(xx > 1.0f ? xh / xx : 0.0f) / kPitch);
        const float wantRoll = kRoll * std::tanh(1.2f * std::atan(yy > 1.0f ? yh / yy : 0.0f) / kRoll);
        const float wantHeave = mean + std::tan(wantPitch) * mx - std::tan(wantRoll) * my;

        // A heavy hull answers late and carries on: it is pushed toward where the water wants it by a spring with a
        // little less than full damping. So it climbs a crest bow up, tips over late and drops into the trough.
        const float want[3] = { wantHeave, wantPitch, wantRoll };
        constexpr float kStiff[3] = { 2.6f, 2.35f, 2.2f }, kDamp[3] = { 0.6f, 0.55f, 0.5f };
        if (!m.floating) {
            m.lift = 0.0f;
            for (int i = 0; i < 3; ++i) {
                m.pose[i] = want[i];
                m.rate[i] = 0.0f;
            }
            m.floating = true;
        }
        for (float left = dt; left > 0.0f; left -= 0.02f) {
            const float step = left < 0.02f ? left : 0.02f;
            for (int i = 0; i < 3; ++i) {
                m.rate[i] += (kStiff[i] * kStiff[i] * (want[i] - m.pose[i]) - 2.0f * kDamp[i] * kStiff[i] * m.rate[i]) * step;
                m.pose[i] += m.rate[i] * step;
            }
        }
        const float pitch = m.pose[1];
        const float roll = m.pose[2] + m.lean * open;
        const float slopeAlong = std::tan(-pitch), slopeAcross = std::tan(roll);
        // A hull floats: where the water under any part of the deck would stand more than a yard and a half over its
        // waterline, it is carried up (quickly), and settles back once the crest has passed (slowly).
        float over = 0.0f;
        for (size_t i = 0; i < s_over.size(); ++i) {
            const float stands = s_water[i] - (m.pose[0] + slopeAlong * s_over[i].x + slopeAcross * s_over[i].y);
            over = stands > over ? stands : over;
        }
        const float need = over > 1.5f ? (over - 1.5f) * Clamp(open, 0.0f, 1.0f) : 0.0f;
        m.lift += (need - m.lift) * Clamp(dt * (need > m.lift ? 4.0f : 1.0f), 0.0f, 1.0f);
        const float heave = m.pose[0] + m.lift;
        m.moving = open > 0.0f;

        C44Matrix frame = C44Matrix::RotationAroundZ(facing);
        frame.d0 = p.x;
        frame.d1 = p.y;
        frame.d2 = p.z;
        C44Matrix tilt;
        tilt.Identity();
        tilt.RotateAroundX(roll);
        tilt.RotateAroundY(pitch);
        tilt.d2 = heave;

        // Where this ship is now, for the wake it leaves on the water (ShipWake.h).
        if (m.moving && box.empty() && Shape(ship->m_obj->m_entryID, *deck).span[3] > 0.0f) {
            const SeaSwell::HullShape& shape = Shape(ship->m_obj->m_entryID, *deck);
            const float stern = shape.span[0] + 1.0f, bow = shape.span[0] + 9.0f / shape.span[1], mid = shape.span[2];
            ShipWake::Point w{};
            w.x = p.x + fx * stern - fy * mid;
            w.y = p.y + fy * stern + fx * mid;
            w.bx = p.x + fx * bow - fy * mid;
            w.by = p.y + fy * bow + fx * mid;
            w.nx = -fy;
            w.ny = fx;
            w.speed = m.speed;
            w.power = Clamp((m.speed - 1.0f) / 9.0f, 0.0f, 1.0f);
            w.beam = shape.plane[3];
            w.born = now;
            ShipWake::Record(ship->m_obj->m_guid.m_guid, w);
        }

        // The nearest eight hulls tell the water where their insides are, so waves climb the sides without showing on
        // the decks.
        SeaSwell::State& sea = SeaSwell::Get();
        const float away = (p.x - sea.x) * (p.x - sea.x) + (p.y - sea.y) * (p.y - sea.y);
        if (m.moving && box.empty()) {
            const uint64_t guid = ship->m_obj->m_guid.m_guid;
            SeaSwell::HullShape* slot = nullptr;
            for (SeaSwell::HullShape& h : sea.hulls)
                if (h.guid == guid)
                    slot = &h;
            if (!slot) { // a free or stale place, or else the one furthest off if this ship is nearer
                for (SeaSwell::HullShape& h : sea.hulls) {
                    const bool stale = !h.frameMs || now - h.frameMs > 250;
                    if (stale) {
                        slot = &h;
                        break;
                    }
                    if (h.away > away && (!slot || h.away > slot->away))
                        slot = &h;
                }
            }
            if (slot) {
                SeaSwell::HullShape& h = *slot;
                h = Shape(ship->m_obj->m_entryID, *deck);
                h.span[0] *= shortX; h.span[1] /= shortX; h.span[2] *= shortY;
                for (float& half : h.half)
                    half *= shortY;
                h.guid = guid;
                h.frameMs = now;
                h.away = away;
                h.place[0] = p.x; h.place[1] = p.y; h.place[2] = fx; h.place[3] = fy;
                h.plane[0] = heave; h.plane[1] = slopeAlong; h.plane[2] = slopeAcross;
                // The white water follows the speed: none at rest, all of it from 24 yards a second.
                h.span[3] = 1.0f + Clamp((m.speed - 1.0f) / 23.0f, 0.0f, 1.0f);
            }
        }
        m.delta = frame.AffineInverse() * tilt * frame;
    }

    if (!m.moving)
        return false;
    out = m.delta;
    return true;
}

// The hull this unit is, or stands or sits on (a gunner sits in a cannon that sits on the hull).
inline CGUnit_C* HullOf(CGUnit_C* unit) {
    for (int depth = 0; unit && depth < 3; ++depth) {
        if (Hull(unit->m_obj->m_entryID))
            return unit;
        const uint64_t guid = unit->GetTransportGUID();
        if (!guid)
            break;
        unit = static_cast<CGUnit_C*>(ClntObjMgrObjectPtr(WOWGUID{ guid }, TYPEMASK_UNIT, __FILE__, __LINE__));
    }
    return nullptr;
}

// After the frame's own placement of a unit's model. A model attached to another one already follows it.
inline void Apply(CGUnit_C* unit) {
    CM2Model* model = unit->GetObjectModel();
    if (!model || model->m_attachParent)
        return;
    CGUnit_C* ship = HullOf(unit);
    C44Matrix delta;
    if (ship) {
        if (!Delta(ship, delta))
            return;
    } else {
        // A swimmer at the surface of the open sea rises and falls with the water drawn around it.
        if (!(unit->m_movementData.m_flags & MOVEMENTFLAG_SWIMMING) || !SeaSwell::WaterOn())
            return;
        const C3Vector p = unit->GetPosition();
        if (p.z < -4.0f || p.z > 0.5f) // surface swimmers sit a yard or two under sea level
            return;
        SeaSwell::Update();
        const float rise = SeaSwell::Height(p.x, p.y) * Clamp((p.z + 4.0f) / 1.8f, 0.0f, 1.0f);
        if (rise == 0.0f)
            return;
        delta.Identity();
        delta.d2 = rise;
    }
    SeaSwell::Record(unit->m_obj->m_guid.m_guid, delta);

    // Some frames leave the last transform in place: never tilt it twice.
    static std::unordered_map<uint64_t, C44Matrix> s_drawn;
    C44Matrix& last = s_drawn[unit->m_obj->m_guid.m_guid];
    if (!std::memcmp(&last, &model->m_worldTransform, sizeof(C44Matrix)))
        return;
    model->SetWorldTransform(model->m_worldTransform * delta);
    last = model->m_worldTransform;
}

// Runs Apply on every way out of CGUnit_C::Animate.
struct OnExit {
    CGUnit_C* unit;
    ~OnExit() { Apply(unit); }
};

} // namespace ShipSwell
