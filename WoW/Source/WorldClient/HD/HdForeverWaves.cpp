// SPDX-License-Identifier: GPL-3.0-or-later
#include "WoW/Source/WorldClient/HD/HdForeverWaves.h"

#include <cmath>
#include <cstdarg>
#include <cstdio>
#include <cstring>
#include <utility>
#include <vector>

#include "Engine/Source/ConsoleBase/ConsoleVar.h"
#include "Engine/Source/ConsoleBase/Types.h"
#include "Engine/Source/Os/TimeManager.h"
#include "WoW/Source/WorldClient/LivingWind.h"

namespace {
    const uint32_t kN = 256;
    const uint32_t kTiles = 4;
    const uint32_t kRows = 26;   // the shaders' constant block: 8 tiles x 3 rows, the wind, then size and time
    const float kOceanWind = 1.12f;   // open sea against other water
    const float kRoughest = 2.2f;     // the place never pushes the wind past this: 3 looks smeared

    enum Kind { Init, Order, Evolve, Transform, PackOut, kPrograms };
    const char* const kFiles[kPrograms] = { "init", "order", "evolve", "fft", "pack" };

    GxEffects::Device* s_device = nullptr;
    GxEffects::Program* s_programs[kPrograms] = {};
    GxEffects::Texture* s_reversed = nullptr;   // 256 x 1: the bit-reversed indices
    GxEffects::Texture* s_order = nullptr;      // 8 x 256: the FFT's twiddles and indices
    GxEffects::Texture* s_work[2] = {};
    GxEffects::Texture* s_result = nullptr;     // Dx, Dy, height
    GxEffects::Texture* s_packed[kTiles] = {};
    bool s_failed = false;

    // Ocean and other water are often in view together: each keeps its spectrum and what the water shader reads.
    struct Water {
        GxEffects::Texture* base;          // the spectrum at rest
        GxEffects::Texture* out[kTiles];
        float rest[kRows][4];              // what base was built from (time left out)
        bool haveRest;
        bool ready;                        // out holds this water's waves
        uint32_t lastMs;
        float wind;                        // eased toward the place's wind, 0 = not set yet
        uint32_t windMs;
    };
    Water s_water[2] = {};
    int32_t s_current = 0;
    CVar* s_enabled = nullptr;
    CVar* s_wind = nullptr;
    CVar* s_place = nullptr;
    CVar* s_info = nullptr;

    void RegisterCVars() {
        static bool registered = false;
        if (registered) return;
        registered = true;
        s_enabled = CVar::Register("hdForeverWaves", "HD: 1 = WoW Forever's own wave animation on the graphics card, 0 = the CPU waves (needs hdWaterWaves 1)", 1, "1", nullptr, CATEGORY_GRAPHICS, false, nullptr, false);
        s_wind = CVar::Register("hdForeverWaveWind", "HD: wind strength of the Forever waves, 1 = a calm day (0.1 to 8)", 1, "1.6", nullptr, CATEGORY_GRAPHICS, false, nullptr, false);
        s_place = CVar::Register("hdForeverWavePlace", "HD: 1 = the Forever waves follow the local wind and the ocean is rougher, 0 = one strength everywhere", 1, "1", nullptr, CATEGORY_GRAPHICS, false, nullptr, false);
        s_info = CVar::Register("hdForeverWavesInfo", "HD: Forever waves status (read only)", 0, "off", nullptr, CATEGORY_GRAPHICS, false, nullptr, false);
    }

    bool Fail(const char* why) {
        s_failed = true;
        HD::ForeverWavesLog("failed: %s", why);
        if (s_info) s_info->Set(why, true, false, false, false);
        return false;
    }

    GxEffects::Program* LoadProgram(GxEffects::Device* device, const char* name) {
        char path[260];
        snprintf(path, sizeof(path), "forever_data\\waves\\%s.spv", name);
        FILE* file = fopen(path, "rb");
        if (!file) {
            snprintf(path, sizeof(path), "..\\..\\forever_data\\waves\\%s.spv", name);
            file = fopen(path, "rb");
        }
        if (!file) return nullptr;
        std::vector<uint32_t> code;
        uint32_t word;
        while (fread(&word, sizeof(word), 1, file) == 1) code.push_back(word);
        fclose(file);
        return code.empty() ? nullptr : device->CreateProgram(code.data(), code.size() * sizeof(uint32_t), name);
    }

    // Programs stay with the device; textures are made once.
    bool Create(GxEffects::Device* device) {
        for (int32_t i = 0; i < kPrograms; i++) {
            if (!s_programs[i]) s_programs[i] = LoadProgram(device, kFiles[i]);
            if (!s_programs[i]) return Fail("a shader in forever_data\\waves is missing or refused");
        }
        if (s_result) return true;
        float reversed[kN];
        for (uint32_t i = 0; i < kN; i++) {
            uint32_t r = 0;
            for (uint32_t bit = 0; bit < 8; bit++) r |= ((i >> bit) & 1u) << (7 - bit);
            reversed[i] = static_cast<float>(r);
        }
        const void* level = reversed;
        s_reversed = device->CreateFilled(kN, 1, 1, GxEffects::Format::R32F, &level);
        s_order = device->CreateStorage(8, kN, GxEffects::Format::RGBA32F);
        s_work[0] = device->CreateStorageArray(kN, kN, kTiles, GxEffects::Format::RGBA32F);
        s_work[1] = device->CreateStorageArray(kN, kN, kTiles, GxEffects::Format::RGBA32F);
        s_result = device->CreateStorageArray(kN, kN, kTiles, GxEffects::Format::RGBA32F);
        bool ok = s_reversed && s_order && s_work[0] && s_work[1] && s_result;
        for (uint32_t i = 0; i < kTiles; i++) {
            s_packed[i] = device->CreateStorage(kN, kN, GxEffects::Format::RGBA16F);
            ok = ok && s_packed[i];
        }
        for (Water& water : s_water) {
            water.base = device->CreateStorageArray(kN, kN, kTiles, GxEffects::Format::RGBA32F);
            ok = ok && water.base;
            for (uint32_t i = 0; i < kTiles; i++) {
                water.out[i] = device->CreateChain(kN, kN, GxEffects::Format::RGBA16F);
                ok = ok && water.out[i];
            }
        }
        return ok || Fail("a texture cannot be made");
    }

    // hdForeverWaveWind, moved by the world wind where the player stands (WindProfile.cdbc, weather and storm fronts)
    // and raised over the ocean. Eased and stepped so the spectrum changes gently and rarely.
    float PlaceWind(Water& water, bool ocean, uint32_t now) {
        float base = s_wind ? s_wind->m_floatValue : 1.6f;
        base = base < 0.1f ? 0.1f : (base > 8.0f ? 8.0f : base);
        float target = base;
        const bool follow = !s_place || s_place->m_intValue != 0;
        if (follow) {
            if (LivingWind::Active()) {
                float local = LivingWind::Strength();
                local = local < 0.0f ? 0.0f : (local > 1.0f ? 1.0f : local);
                target *= 1.0f + 0.6f * (local - 0.45f);   // 0.45 is an ordinary day
            }
            if (ocean) target *= kOceanWind;
            const float most = base > kRoughest ? base : kRoughest;
            if (target > most) target = most;
        }
        float elapsed = static_cast<float>(now - water.windMs) * 0.001f;
        water.windMs = now;
        if (water.wind <= 0.0f || !follow || std::fabs(target - water.wind) > 1.0f) {
            water.wind = target;
        } else {
            if (elapsed > 0.1f) elapsed = 0.1f;
            const float most = 0.08f * elapsed;
            const float change = target - water.wind;
            water.wind += change > most ? most : (change < -most ? -most : change);
        }
        return std::floor(water.wind * 20.0f + 0.5f) / 20.0f;
    }

    void Constants(float rows[kRows][4], const HD::ForeverWaveTile* tiles, int32_t count, float heading, float wind) {
        memset(rows, 0, sizeof(float) * 4 * kRows);
        for (int32_t i = 0; i < count; i++) {
            const float* v = tiles[i].values;
            const float entry[3][4] = { { v[3], v[4], v[5], 0.0f }, { v[6], v[7], v[8], 0.0f }, { v[0], v[2], v[1], tiles[i].size } };
            memcpy(rows[3 * i], entry, sizeof(entry));
        }
        rows[24][0] = std::cos(heading);
        rows[24][1] = std::sin(heading);
        rows[24][2] = wind;
        const uint32_t side = kN;
        memcpy(&rows[25][0], &side, sizeof(side));   // read as an integer
    }

    bool Run(GxEffects::Device* device, Kind kind, uint32_t x, uint32_t y, uint32_t z, const float (*rows)[4], uint32_t rowCount,
             GxEffects::Texture* image, GxEffects::Texture* t0, GxEffects::Texture* t1) {
        GxEffects::Compute c;
        c.program = s_programs[kind];
        c.groupsX = x;
        c.groupsY = y;
        c.groupsZ = z;
        c.constants = rows;
        c.constantRows = rowCount;
        c.images[0] = image;
        c.textures[0].texture = t0;
        c.textures[1].texture = t1;
        return device->Dispatch(c);
    }
}

void HD::ForeverWavesLog(const char* format, ...) {
    static int32_t lines = 0;
    if (lines >= 400) return;
    FILE* file = fopen("Logs\\forever_waves.log", lines ? "a" : "w");
    if (!file) return;
    lines++;
    fprintf(file, "%u ", static_cast<uint32_t>(OsGetAsyncTimeMs()));
    va_list args;
    va_start(args, format);
    vfprintf(file, format, args);
    va_end(args);
    fputc('\n', file);
    fclose(file);
}

bool HD::ForeverWavesEnabled() {
    RegisterCVars();
    return s_enabled && s_enabled->m_intValue != 0;
}

bool HD::ForeverWavesUpdate(GxEffects::Device* device, const ForeverWaveTile* tiles, int32_t count, float heading, float scale, bool ocean) {
    RegisterCVars();
    if (device != s_device) {
        ForeverWavesRelease();
        s_device = device;
    }
    if (!device || s_failed || count < 1) return false;
    if (count > static_cast<int32_t>(kTiles)) count = kTiles;
    if (!Create(device)) return false;

    s_current = ocean ? 1 : 0;
    Water& water = s_water[s_current];
    const uint32_t now = OsGetAsyncTimeMs();
    float rows[kRows][4];
    Constants(rows, tiles, count, heading, PlaceWind(water, ocean, now));
    const bool same = water.haveRest && memcmp(rows, water.rest, sizeof(rows)) == 0;
    // several water draws in one frame share one update
    if (same && water.ready && now - water.lastMs < 8u) return true;

    const float step = water.ready ? static_cast<float>(now - water.lastMs) * 0.001f : 0.0f;
    water.lastMs = now;
    const float time = static_cast<float>(now % 3600000u) * 0.001f;   // wraps once an hour

    float frame[kRows][4];
    memcpy(frame, rows, sizeof(rows));
    frame[25][1] = step > 0.1f ? 0.1f : step;
    frame[25][2] = time;
    const uint32_t layers = static_cast<uint32_t>(count);

    if (!same) {
        // one line when this water first appears or its wind has moved noticeably
        static float logged[2] = {};
        if (std::fabs(rows[24][2] - logged[s_current]) >= 0.2f) {
            logged[s_current] = rows[24][2];
            HD::ForeverWavesLog("%s: %d tiles, first %.0f yards, wind %.2f (local %.2f)", ocean ? "ocean" : "water", count, tiles[0].size,
                                rows[24][2], LivingWind::Active() ? LivingWind::Strength() : -1.0f);
        }
        if (!Run(device, Init, kN / 8, kN / 8, layers, frame, kRows, water.base, nullptr, nullptr)) return water.ready;
        if (!Run(device, Order, 8, kN / 16, 1, frame, kRows, s_order, nullptr, s_reversed)) return water.ready;
        memcpy(water.rest, rows, sizeof(rows));
        water.haveRest = true;
    }
    // the spectrum at this time, then the inverse FFT along each direction
    if (!Run(device, Evolve, kN / 8, kN / 8, layers, frame, kRows, s_work[0], nullptr, water.base)) return water.ready;
    float direction[1][4] = {};
    for (uint32_t pass = 0; pass < 2; pass++) {
        memcpy(&direction[0][0], &pass, sizeof(pass));
        if (!Run(device, Transform, 1, kN, layers, direction, 1, pass ? s_result : s_work[1], s_order, pass ? s_work[1] : s_work[0])) return water.ready;
    }

    float pack[2][4] = {};
    for (int32_t i = 0; i < count; i++) pack[0][i] = tiles[i].size;
    pack[1][0] = scale;
    pack[1][1] = static_cast<float>(count);
    GxEffects::Compute c;
    c.program = s_programs[PackOut];
    c.groupsX = kN / 8;
    c.groupsY = kN / 8;
    c.constants = pack;
    c.constantRows = 2;
    c.textures[0].texture = s_result;
    for (uint32_t i = 0; i < kTiles; i++) c.images[i] = s_packed[i];
    bool copied = device->Dispatch(c);
    for (uint32_t i = 0; i < kTiles && copied; i++) copied = device->CopyToChain(s_packed[i], water.out[i]);
    if (!copied) {
        static uint32_t missed = 0;
        if ((missed++ % 600u) == 0u) HD::ForeverWavesLog("update skipped (%u so far), ready %d", missed, water.ready ? 1 : 0);
        return water.ready;
    }
    if (!water.ready && s_info) s_info->Set("running", true, false, false, false);
    water.ready = true;
    return true;
}

GxEffects::Texture* HD::ForeverWavesTexture(int32_t cascade) {
    return cascade >= 0 && cascade < static_cast<int32_t>(kTiles) ? s_water[s_current].out[cascade] : nullptr;
}

void HD::ForeverWavesRelease() {
    if (s_device) {
        GxEffects::Texture** all[] = { &s_reversed, &s_order, &s_work[0], &s_work[1], &s_result,
                                       &s_packed[0], &s_packed[1], &s_packed[2], &s_packed[3] };
        for (GxEffects::Texture** t : all) {
            s_device->Destroy(*t);
            *t = nullptr;
        }
        for (Water& water : s_water) {
            s_device->Destroy(water.base);
            for (GxEffects::Texture* t : water.out) s_device->Destroy(t);
        }
    }
    // programs belong to the device and go with it
    for (int32_t i = 0; i < kPrograms; i++) s_programs[i] = nullptr;
    s_failed = false;
    memset(s_water, 0, sizeof(s_water));
    s_current = 0;
    s_device = nullptr;
}
