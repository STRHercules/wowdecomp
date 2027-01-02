// Aetheria: see HdSpeedLines.h. The streaks are specks of air that stand still while the ship passes them, each drawn
// back along the way the ship came in the last quarter second, so they lean and bend with it through a turn.
#include "WoW/Source/WorldClient/HD/HdSpeedLines.h"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdlib>

#include "Engine/Source/Gx/GxEffects.h"
#include "Engine/Source/Tempest/C3Vector.h"
#include "WoW/Source/WorldClient/World.h"
#include "WoW/Source/WorldClient/HD/HdCamera.h"
#include "WoW/Source/WorldClient/HD/SeaSwell.h"
#include "WoW/Source/WorldClient/HD/ShipWake.h"

namespace {
#include "WoW/Source/WorldClient/HD/Shaders/SpeedLinesSpirv.inc"

    constexpr int kStreaks = 44;
    constexpr int kPieces = 3;                       // a streak bends in this many
    constexpr int kVertices = kStreaks * kPieces * 6;
    constexpr float kSpan = 0.24f;                   // seconds of the ship's way a streak covers
    constexpr float kFaint = 0.16f;                  // the strongest a streak ever gets
    constexpr float kSlow = 11.0f, kFast = 22.0f;    // yards a second: none at or below kSlow

    struct Speck {
        float x = 0, y = 0, z = 0, age = 0, life = 0, weight = 0;
    };

    struct State {
        GxEffects::Device* device = nullptr;
        const GxEffects::Program* vertex = nullptr;
        const GxEffects::Program* fragment = nullptr;
        GxEffects::Texture* table = nullptr;
        GxEffects::Texture* depth = nullptr;
        uint32_t width = 0, height = 0, ms = 0;
        bool failed = false;
    };

    State s_state;
    Speck s_specks[kStreaks];
    float s_table[kVertices][4];

    float Random(float low, float high) { return low + (high - low) * (std::rand() / static_cast<float>(RAND_MAX)); }

    // Where the ship was `ago` seconds before now, from the points of its wake.
    bool Was(const std::vector<ShipWake::Point>& points, uint32_t now, float ago, float& x, float& y) {
        const float at = static_cast<float>(now) - ago * 1000.0f;
        for (size_t n = points.size(); n-- > 1;) {
            const ShipWake::Point& a = points[n - 1];
            const ShipWake::Point& b = points[n];
            if (static_cast<float>(a.born) > at) continue;
            const float span = static_cast<float>(b.born - a.born);
            const float t = span > 0.0f ? std::min(1.0f, (at - a.born) / span) : 1.0f;
            x = a.x + (b.x - a.x) * t;
            y = a.y + (b.y - a.y) * t;
            return true;
        }
        return false;
    }

    bool Ready(GxEffects::Device* device, uint32_t width, uint32_t height) {
        State& st = s_state;
        if (device != st.device) {
            st = State();
            st.device = device;
        }
        if (st.failed) return false;
        if (!st.vertex) {
            st.vertex = device->CreateProgram(kSpeedLinesVert, sizeof kSpeedLinesVert, "Speed lines vertex");
            st.fragment = device->CreateProgram(kSpeedLinesFrag, sizeof kSpeedLinesFrag, "Speed lines");
            st.table = device->CreateTexture(kVertices, 1, GxEffects::Format::RGBA32F, false);
            if (!st.vertex || !st.fragment || !st.table) {
                st.failed = true;
                return false;
            }
        }
        if (st.width != width || st.height != height) {
            device->Destroy(st.depth);
            st.depth = device->CreateTexture(width, height, GxEffects::Format::Depth, false);
            st.width = width;
            st.height = height;
        }
        return st.depth != nullptr;
    }
}

void HD::SpeedLines::World() {
    if (!SeaSwell::ShipsOn()) return;
    const uint32_t now = FrameTime::s_curTimeMs;

    // The ship the player is on or beside: the nearest hull the water knows.
    const SeaSwell::HullShape* hull = nullptr;
    for (const SeaSwell::HullShape& h : SeaSwell::Get().hulls)
        if (h.frameMs && now - h.frameMs <= 250 && h.away < 2500.0f && (!hull || h.away < hull->away)) hull = &h;
    if (!hull) return;
    const auto found = ShipWake::Trails().find(hull->guid);
    if (found == ShipWake::Trails().end() || found->second.points.size() < 2) return;
    const std::vector<ShipWake::Point>& path = found->second.points;
    const ShipWake::Point& here = path.back();
    const float fast = SeaSwell::Clamp((here.speed - kSlow) / (kFast - kSlow), 0.0f, 1.0f);
    if (fast <= 0.0f || now - here.born > 250) return;

    float pathX[kPieces + 1], pathY[kPieces + 1];
    pathX[0] = here.x;
    pathY[0] = here.y;
    for (int k = 1; k <= kPieces; ++k)
        if (!Was(path, here.born, kSpan * k / kPieces, pathX[k], pathY[k])) return;

    GxEffects::Device* device = GxEffects::Get();
    const HD::Camera& camera = HD::CurrentCamera();
    const float* p = camera.projection;
    uint32_t width = 0, height = 0;
    if (!device || !device->TargetSize(width, height) || !camera.valid || !(camera.maxZ > camera.minZ) || p[0] == 0.0f ||
        p[5] == 0.0f || std::fabs(p[11] - 1.0f) > 1e-3f || !(p[14] < 0.0f) || !Ready(device, width, height))
        return;

    const float dt = s_state.ms ? SeaSwell::Clamp((now - s_state.ms) * 0.001f, 0.0f, 0.1f) : 0.0f;
    s_state.ms = now;
    const float fx = here.ny, fy = -here.nx; // forward: the left of the hull turned a quarter right
    const C3Vector eye = CWorldScene::s_activeWorldView;
    const float* view = camera.view;
    const auto project = [&](float x, float y, float z, float* out) {
        const float dx = x - eye.x, dy = y - eye.y, dz = z - eye.z;
        const float vx = dx * view[0] + dy * view[4] + dz * view[8];
        const float vy = dx * view[1] + dy * view[5] + dz * view[9];
        const float vz = dx * view[2] + dy * view[6] + dz * view[10];
        if (vz < 1.0f) return false;
        out[0] = vx / vz * p[0] + p[8];
        out[1] = vy / vz * p[5] + p[9];
        out[2] = vz;
        return true;
    };

    int count = 0;
    for (Speck& s : s_specks) {
        s.age += dt;
        const float along = (s.x - here.x) * fx + (s.y - here.y) * fy;
        const float across = (s.y - here.y) * fx - (s.x - here.x) * fy;
        if (s.age >= s.life || along < -20.0f || along > 70.0f || std::fabs(across) > 45.0f) {
            const float a = Random(0.0f, 55.0f), side = (std::rand() & 1 ? 1.0f : -1.0f) * Random(here.beam + 2.0f, here.beam + 22.0f);
            s.x = here.x + fx * a - fy * side;
            s.y = here.y + fy * a + fx * side;
            s.z = Random(2.0f, 16.0f);
            s.age = 0.0f;
            s.life = Random(0.9f, 2.4f);
            s.weight = Random(0.5f, 1.0f);
        }
        const float strength = kFaint * fast * s.weight * SeaSwell::Clamp(s.age * 4.0f, 0.0f, 1.0f) *
            SeaSwell::Clamp((s.life - s.age) * 3.0f, 0.0f, 1.0f);
        if (strength <= 0.004f) continue;
        for (int k = 0; k < kPieces; ++k) {
            float a[3], b[3];
            if (!project(s.x + here.x - pathX[k], s.y + here.y - pathY[k], s.z, a) ||
                !project(s.x + here.x - pathX[k + 1], s.y + here.y - pathY[k + 1], s.z, b))
                continue;
            // The width in pixels: a few centimetres of air, never under a pixel and a half.
            float sx = (b[0] - a[0]) * camera.width * 0.5f, sy = (b[1] - a[1]) * camera.height * 0.5f;
            const float length = std::sqrt(sx * sx + sy * sy);
            if (length < 0.5f) continue;
            const float wide = SeaSwell::Clamp(0.05f * std::fabs(p[5]) * camera.height * 0.5f / a[2], 1.5f, 4.0f);
            const float ox = -sy / length * wide * 2.0f / camera.width, oy = sx / length * wide * 2.0f / camera.height;
            const float sa = strength * std::sin(3.14159f * (k + 0.2f) / (kPieces + 0.4f));
            const float sb = strength * std::sin(3.14159f * (k + 1.2f) / (kPieces + 0.4f));
            const float quad[6][4] = {
                { a[0] + ox, a[1] + oy, a[2], sa }, { a[0] - ox, a[1] - oy, a[2], -sa }, { b[0] + ox, b[1] + oy, b[2], sb },
                { b[0] + ox, b[1] + oy, b[2], sb }, { a[0] - ox, a[1] - oy, a[2], -sa }, { b[0] - ox, b[1] - oy, b[2], -sb },
            };
            for (const auto& v : quad) {
                s_table[count][0] = v[0];
                s_table[count][1] = v[1];
                s_table[count][2] = v[2];
                s_table[count][3] = v[3];
                ++count;
            }
        }
    }
    if (!count) return;
    for (int n = count; n < kVertices; ++n) s_table[n][0] = s_table[n][1] = s_table[n][2] = s_table[n][3] = 0.0f;

    // depth = atInfinity + perInverseZ / z, as the fireflies pass.
    const float span = camera.maxZ - camera.minZ;
    const float light = SeaSwell::Daylight();
    const float constants[2][4] = {
        { camera.minZ + span * (1.0f + p[10]) * 0.5f, span * p[14] * 0.5f, camera.minZ + span * 0.99999f, 0.0f },
        { 0.88f * light, 0.92f * light, 0.96f * light, 1.0f },
    };
    GxEffects::Pass pass;
    pass.x = static_cast<int32_t>(camera.x);
    pass.y = static_cast<int32_t>(camera.y);
    pass.width = static_cast<uint32_t>(camera.width);
    pass.height = static_cast<uint32_t>(camera.height);
    pass.program = s_state.fragment;
    pass.vertexProgram = s_state.vertex;
    pass.points = static_cast<uint32_t>(count);
    pass.triangles = true;
    pass.textures[0].texture = s_state.table;
    pass.textures[1].texture = s_state.depth;
    pass.constants = constants;
    pass.constantRows = 2;
    pass.blend = GxEffects::Blend::Alpha;
    pass.writeMask = 0x7;
    if (device->Upload(s_state.table, s_table) && device->CopyDepth(s_state.depth)) device->Draw(pass);
}
