// Not in the original binary. See HdLand.h.
#include "WoW/Source/WorldClient/HD/HdLand.h"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <vector>

#include "WoW/Source/WorldClient/Map.h"
#include "WoW/Source/WorldClient/MapChunk.h"
#include "WoW/Source/WorldClient/Storms.h"
#include "WoW/Source/WorldClient/Types.h"
#include "WoW/Source/WorldClient/World.h"

namespace {
    using namespace HD::Land;

    constexpr uint32_t kProbesPerFrame = 160;
    constexpr double kDigestSeconds = 0.5;
    constexpr double kRecheckSeconds = 30.0;        // terrain streams in, or what was not there is
    constexpr int32_t kMask = kSide - 1;
    constexpr int32_t kWide = 6;                    // texels to each side the land is smoothed over

    struct Texel {
        int32_t i = INT32_MIN, j = 0;
        float z = 0.0f;
        bool known = false, water = false;
        double checked = 0.0;
    };

    Texel s_texels[kSide * kSide];
    float s_out[kSide * kSide][4];
    float s_smooth[kSide * kSide];
    uint32_t s_version = 0;
    int32_t s_map = -1;
    uint32_t s_next = 0;
    double s_digested = -1.0e9;
    float s_top = 0.0f;
    bool s_changed = false;

    double Now() { return std::chrono::duration<double>(std::chrono::steady_clock::now().time_since_epoch()).count(); }

    void Probe(Texel& texel, double now) {
        C3Vector at((texel.i + 0.5f) * kStep, (texel.j + 0.5f) * kStep, 0.0f);
        CMapChunk* chunk = nullptr;
        float z = 0.0f;
        texel.checked = now;
        texel.known = CMap::LinkStaticEntityGetChunk(at, &z, &chunk) && chunk;
        texel.water = false;
        if (!texel.known) return;
        const C3Vector bed(at.x, at.y, z);
        int32_t type = 0;
        float level = 0.0f;
        if (CMap::QueryLiquidTerrain(&bed, &type, &level, 0) && level > z) {
            texel.water = true;
            z = level;
        }
        texel.z = z;
    }

    // The mean over kWide texels to each side, of what is known; around the ring in both directions.
    void Blur(const std::vector<float>& value, const std::vector<float>& weight, int32_t wide, std::vector<float>& out) {
        static std::vector<float> s_v, s_w;
        s_v.assign(kSide * kSide, 0.0f);
        s_w.assign(kSide * kSide, 0.0f);
        out.resize(kSide * kSide);
        for (int32_t j = 0; j < kSide; ++j)
            for (int32_t i = 0; i < kSide; ++i)
                for (int32_t d = -wide; d <= wide; ++d) {
                    const int32_t from = j * kSide + ((i + d) & kMask);
                    s_v[j * kSide + i] += value[from] * weight[from];
                    s_w[j * kSide + i] += weight[from];
                }
        for (int32_t j = 0; j < kSide; ++j)
            for (int32_t i = 0; i < kSide; ++i) {
                float v = 0.0f, w = 0.0f;
                for (int32_t d = -wide; d <= wide; ++d) {
                    const int32_t from = ((j + d) & kMask) * kSide + i;
                    v += s_v[from];
                    w += s_w[from];
                }
                out[j * kSide + i] = w > 0.0f ? v / w : 0.0f;
            }
    }

    void Digest() {
        static std::vector<float> s_z(kSide * kSide), s_known(kSide * kSide), s_water(kSide * kSide), s_mean, s_wet;
        s_top = -1.0e6f;
        for (size_t n = 0; n < s_z.size(); ++n) {
            s_known[n] = s_texels[n].known ? 1.0f : 0.0f;
            s_z[n] = s_texels[n].z;
            s_water[n] = s_texels[n].water ? 1.0f : 0.0f;
            if (s_texels[n].known) s_top = std::max(s_top, s_texels[n].z);
        }
        Blur(s_z, s_known, kWide, s_mean);
        Blur(s_water, s_known, 2, s_wet);
        for (size_t n = 0; n < s_z.size(); ++n) {
            s_smooth[n] = s_mean[n];
            s_out[n][0] = s_known[n] > 0.0f ? s_z[n] : s_mean[n];
            s_out[n][1] = s_known[n] * Storms::Smooth(-0.5f, 7.0f, s_mean[n] - s_z[n]);
            s_out[n][2] = s_wet[n];
            s_out[n][3] = s_known[n];
        }
        ++s_version;
    }

    int32_t Index(int32_t i, int32_t j) { return (j & kMask) * kSide + (i & kMask); }
}

void HD::Land::Update() {
    if (s_map != s_mapId) {
        s_map = s_mapId;
        for (Texel& texel : s_texels) texel = Texel();
        s_changed = true;
    }
    const double now = Now();
    const C3Vector& eye = CWorldScene::s_activeWorldView;
    const int32_t ei = static_cast<int32_t>(std::floor(eye.x / kStep)) - kSide / 2, ej = static_cast<int32_t>(std::floor(eye.y / kStep)) - kSide / 2;
    // Round the ring from where the last frame stopped; what has scrolled in is unknown until its turn.
    uint32_t probes = 0;
    for (uint32_t n = 0; n < kSide * kSide && probes < kProbesPerFrame; ++n) {
        const uint32_t at = s_next;
        s_next = (s_next + 1) % (kSide * kSide);
        const int32_t i = ei + ((static_cast<int32_t>(at % kSide) - ei) & kMask), j = ej + ((static_cast<int32_t>(at / kSide) - ej) & kMask);
        Texel& texel = s_texels[at];
        const bool moved = texel.i != i || texel.j != j;
        if (!moved && now - texel.checked < (texel.known ? kRecheckSeconds : 3.0)) continue;
        texel.i = i;
        texel.j = j;
        Probe(texel, now);
        ++probes;
        s_changed = true;
    }
    if (s_changed && now - s_digested > kDigestSeconds) {
        s_digested = now;
        s_changed = false;
        Digest();
    }
}

const float (*HD::Land::Texels())[4] { return s_out; }
uint32_t HD::Land::Version() { return s_version; }
float HD::Land::Top() { return s_top; }

bool HD::Land::Smoothed(float x, float y, float& z) {
    const float fx = x / kStep - 0.5f, fy = y / kStep - 0.5f;
    const int32_t i = static_cast<int32_t>(std::floor(fx)), j = static_cast<int32_t>(std::floor(fy));
    z = 0.0f;
    for (int32_t corner = 0; corner < 4; ++corner) {
        const int32_t ci = i + (corner & 1), cj = j + (corner >> 1);
        if (s_out[Index(ci, cj)][3] <= 0.0f) return false;
        z += s_smooth[Index(ci, cj)] * (1.0f - std::fabs(fx - ci)) * (1.0f - std::fabs(fy - cj));
    }
    return true;
}

float HD::Land::Water(float x, float y) { return s_out[Index(static_cast<int32_t>(std::floor(x / kStep)), static_cast<int32_t>(std::floor(y / kStep)))][2]; }
