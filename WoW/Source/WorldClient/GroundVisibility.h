#pragma once
#include "GroundDepth.h"
#include "Engine/Source/Gx/GxEffects.h"
#include <cstring>
#include <vector>

namespace GroundDepth {
struct Eye { float x, y, z; };

struct SceneBounds {
    static constexpr uint32_t width = 256, maskWidth = width / 16, maxCount = 65536;
    GxEffects::Texture *bounds = nullptr, *mask = nullptr;
    GxEffects::Program* shader = nullptr;
    std::vector<Sphere> resident;
    uint32_t count = 0, uploads = 0, hits = 0;

    static bool Hidden(const float* data, size_t index) {
        const float value = data[index / 16];
        return value >= 1.f && value <= 65535.f && value == float(uint32_t(value)) &&
               (uint32_t(value) & (1u << (index % 16)));
    }

    void Clear(GxEffects::Device* d) {
        if (d) {
            d->Destroy(bounds);
            d->Destroy(mask);
        }
        bounds = mask = nullptr;
        resident.clear();
        count = 0;
    }

    bool Dispatch(GxEffects::Device* d, GxEffects::Texture* grid, const View& v,
                  Eye eye, const std::vector<Sphere>& scene) {
        using namespace GxEffects;
        if (!d || !grid || scene.empty() || scene.size() > maxCount || !v.width || !v.height ||
            !(v.left >= 0 && v.right <= 1 && v.top >= 0 && v.bottom <= 1 &&
              v.right > v.left && v.bottom > v.top && v.minZ >= 0 && v.maxZ <= 1 && v.maxZ > v.minZ))
            return false;
        if (!shader) {
            static constexpr uint32_t code[] = {
#include "GroundVisibility.inc"
            };
            shader = d->CreateProgram(code, sizeof code, "GPU scenery visibility");
            if (!shader) return false;
        }
        if (scene.size() > resident.size()) {
            Clear(d);
            uint32_t rows = 1;
            while (rows * width < scene.size()) rows *= 2;
            bounds = d->CreateTexture(width, rows, Format::RGBA32F, false);
            mask = d->CreateStorage(maskWidth, rows, Format::R32F);
            if (!bounds || !mask) { Clear(d); return false; }
            resident.resize(rows * width);
        }
        static_assert(sizeof(Sphere) == 16);
        const size_t bytes = scene.size() * sizeof(Sphere);
        if (count != scene.size() || std::memcmp(resident.data(), scene.data(), bytes)) {
            count = 0;
            std::memcpy(resident.data(), scene.data(), bytes);
            if (!d->Upload(bounds, resident.data())) return false;
            count = uint32_t(scene.size());
            ++uploads;
        } else ++hits;
        struct Push {
            float clip[16], rect[4], extentDepth[4];
            Eye eye;
            uint32_t count;
        } push{{}, {v.left,v.top,v.right,v.bottom}, {float(v.width),float(v.height),v.minZ,v.maxZ}, eye, count};
        static_assert(sizeof(Push) == 112);
        std::memcpy(push.clip, v.m, sizeof v.m);
        Compute cmd;
        cmd.program = shader;
        cmd.textures[0].texture = grid;
        cmd.textures[1].texture = bounds;
        cmd.images[0] = mask;
        cmd.groupsX = (count+63)/64;
        cmd.push = &push;
        cmd.pushBytes = sizeof push;
        return d->Dispatch(cmd);
    }
};
}
