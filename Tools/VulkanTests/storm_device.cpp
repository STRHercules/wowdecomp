// The storms' shader on the local GPU, over a plain with hills: a storm shows, the hills hide it, a bolt strikes.
// Writes storm_*.ppm to look at. `storm_device 2560 1440` sets the size.
#include "Engine/Source/Gx/CGxDeviceVulkan/Vulkan/Context.hpp"
#include "Engine/Source/Gx/CGxDeviceVulkan/Vulkan/Frame.hpp"
#include "Engine/Source/Gx/CGxDeviceVulkan/Vulkan/Log.hpp"
#include "Engine/Source/Gx/CGxDeviceVulkan/Vulkan/Memory.hpp"
#include "Engine/Source/Gx/CGxDeviceVulkan/Vulkan/Texture.hpp"
#include "Engine/Source/Gx/GxEffects.h"
#include "WoW/Source/WorldClient/HD/StormView.h"

#include <chrono>
#include <cstdarg>
#include <cstdio>
#include <cstdlib>
#include <string>
#include <vector>

namespace gxvk::log {
void Write(Level level, const char* format, ...) {
    if (level < Warn) return;
    va_list args;
    va_start(args, format);
    std::vprintf(format, args);
    va_end(args);
    std::puts("");
}
}

namespace {
#include "WoW/Source/WorldClient/HD/Shaders/StormSpirv.inc"
namespace other {
#include "WoW/Source/WorldClient/HD/Shaders/Spirv.inc"
}

void Check(bool pass, const char* message) {
    if (!pass) { std::fprintf(stderr, "FAILED: %s\n", message); std::exit(1); }
}
}

int main(int argc, char** argv) {
    using namespace gxvk::vk;
    using namespace Storms;
    const uint32_t W = argc > 1 ? std::atoi(argv[1]) : 1280, H = argc > 2 ? std::atoi(argv[2]) : 720;
    HWND window = CreateWindowExA(0, "STATIC", "Storm", WS_OVERLAPPEDWINDOW, 0, 0, 320, 240, nullptr, nullptr, GetModuleHandleA(nullptr), nullptr);
    Check(window && context::Bring(window) == context::Attempt::Done && memory::Init() && texture::Init(), "hidden Vulkan device");
    texture::Image image{};
    Check(texture::CreateTarget(W, H, 1, false, VK_FORMAT_B8G8R8A8_UNORM, image), "render target");
    frame::SetTarget(&image, 0);
    const float black[4] = {};
    frame::Clear(3, black, nullptr);
    Check(frame::Pass(), "open frame");
    GxEffects::Device* device = GxEffects::Get();
    Check(device, "GxEffects device");
    auto* storm = device->CreateProgram(kStormFrag, sizeof kStormFrag, "storm");
    auto* copy = device->CreateProgram(other::kCopyFrag, sizeof other::kCopyFrag, "copy");
    auto* target = device->CreateTexture(W, H, GxEffects::Format::BGRA8, true);
    const auto texels = StormView::NoiseTexels();
    const void* levels[] = { texels.data() };
    auto* noise = device->CreateFilled(StormView::kNoiseSize, StormView::kNoiseSize, 1, GxEffects::Format::BGRA8, levels);
    Check(storm && copy && target && noise, "programs and textures");

    // The camera looks north, 6 degrees up, two yards over a plain with hills to the left.
    const float p5 = 1.0f / std::tan(0.45f), p0 = p5 * H / W, tilt = 0.105f;
    const float viewRows[3][3] = { { 0, -1, 0 }, { -std::sin(tilt), 0, std::cos(tilt) }, { std::cos(tilt), 0, std::sin(tilt) } };
    const float perInverse = -0.2f;     // depth = 1 + this / z
    std::vector<uint32_t> ground(W * H), out(W * H);
    std::vector<float> depth(W * H);
    GxEffects::Texture *groundTexture = nullptr, *depthTexture = nullptr;
    StormView::Look look = {};
    auto scene = [&](bool night) {
        const float fog[3] = { night ? 0.055f : 0.62f, night ? 0.07f : 0.72f, night ? 0.12f : 0.80f };
        const float zenith[3] = { night ? 0.012f : 0.25f, night ? 0.018f : 0.45f, night ? 0.05f : 0.78f };
        const float grass[3] = { night ? 0.018f : 0.24f, night ? 0.03f : 0.36f, night ? 0.03f : 0.14f };
        look.camera[2] = 2;
        look.yield = 1;
        look.ground = 0;
        for (int i = 0; i < 3; ++i) { look.fog[i] = fog[i]; look.light[i] = night ? 0.14f + 0.03f * i : 1.0f - 0.08f * i; }
        for (uint32_t y = 0; y < H; ++y) for (uint32_t x = 0; x < W; ++x) {
            const float rx = ((x + 0.5f) / W * 2 - 1) / p0, ry = (1 - (y + 0.5f) / H * 2) / p5;
            float dir[3];
            for (int i = 0; i < 3; ++i) dir[i] = rx * viewRows[0][i] + ry * viewRows[1][i] + viewRows[2][i];
            const float side = dir[1] / dir[0], up = dir[2] / std::sqrt(dir[0] * dir[0] + dir[1] * dir[1]);
            const float hill = side > 0.18f ? 0.09f * Smooth(0.18f, 0.55f, side) * (0.8f + 0.2f * std::sin(side * 21)) : 0.0f;
            float z = 1.0e9f;
            if (up < 0.0f) z = std::min(2.0f / -dir[2], 6000.0f);
            else if (up < hill) z = 900.0f;
            const float haze = z > 1e8f ? 0 : 1 - std::exp(-z / 2500.0f), sky = Smooth(0.0f, 0.6f, up);
            uint32_t texel = 0xFF000000u;
            for (int i = 0; i < 3; ++i) {
                const float v = z > 1e8f ? fog[i] + (zenith[i] - fog[i]) * sky : grass[i] * (up > 0 ? 0.7f : 1.0f) * (1 - haze) + fog[i] * haze;
                texel |= uint32_t(std::clamp(v, 0.0f, 1.0f) * 255 + 0.5f) << (16 - 8 * i);
            }
            ground[y * W + x] = texel;
            depth[y * W + x] = z > 1e8f ? 1.0f : 1.0f + perInverse / z;
        }
        device->Destroy(groundTexture);
        device->Destroy(depthTexture);
        const void* a[] = { ground.data() };
        const void* d[] = { depth.data() };
        groundTexture = device->CreateFilled(W, H, 1, GxEffects::Format::BGRA8, a);
        depthTexture = device->CreateFilled(W, H, 1, GxEffects::Format::R32F, d);
        Check(groundTexture && depthTexture, "scene");
    };
    auto draw = [&](const std::vector<Storm>& storms, const std::vector<StormView::Lit>& bolts, bool on = true) {
        float rows[StormView::kRows][4] = {};
        const bool any = StormView::Fill(look, storms, bolts, rows);
        StormView::Row(rows[0], 0, 0, float(W), float(H));
        StormView::Row(rows[1], 2 / p0, -2 / p5, -1 / p0, 1 / p5);
        StormView::Row(rows[2], 1.0f, perInverse, 0.99999f, 100.0f);
        for (int n = 0; n < 3; ++n) StormView::Row(rows[3 + n], viewRows[n][0], viewRows[n][1], viewRows[n][2], 0);
        GxEffects::Pass pass;
        pass.target = target;
        pass.program = copy;
        pass.textures[0].texture = groundTexture;
        Check(device->Draw(pass), "ground");
        if (!on) return;
        Check(any, "something to draw");
        pass.program = storm;
        pass.textures[0] = { noise, nullptr, true, true };
        pass.textures[1] = { depthTexture };
        pass.constants = rows;
        pass.constantRows = StormView::kRows;
        pass.blend = GxEffects::Blend::Premultiplied;
        pass.writeMask = 7;
        Check(device->Draw(pass), "storm");
    };
    auto shoot = [&](const char* name, float before = 1000.0f) {
        Check(device->Read(target, 0, 0, W, H, out.data()), "readback");
        if (FILE* file = std::fopen((std::string("storm_") + name + ".ppm").c_str(), "wb")) {
            std::fprintf(file, "P6 %u %u 255\n", W, H);
            for (uint32_t v : out) { const unsigned char rgb[3] = { (unsigned char)(v >> 16), (unsigned char)(v >> 8), (unsigned char)v }; std::fwrite(rgb, 1, 3, file); }
            std::fclose(file);
        }
        size_t changed = 0, brighter = 0, hills = 0;
        for (size_t n = 0; n < out.size(); ++n) {
            const int by = int(out[n] >> 8 & 255) - int(ground[n] >> 8 & 255);
            changed += std::abs(by) > 6;
            brighter += by > 60;
            const float z = depth[n] >= 0.99999f ? 1e9f : perInverse / (depth[n] - 1.0f);
            hills += z < before && std::abs(by) > 3;
        }
        std::printf("%s: %.1f%% of the picture changed, %.2f%% much brighter\n", name, 100.0 * changed / out.size(), 100.0 * brighter / out.size());
        Check(hills == 0, "nothing over what stands before the storm");
        return std::pair<size_t, size_t>(changed, brighter);
    };

    const Storm thunder = { 3400, -200, 5, 0, 900, 1, 1, 1, 7001 };
    const Storm shower = { 4300, 2300, 5, 0, 1100, 0.3f, 1, 0, 7002 };
    const Storm rain = { 3300, -3000, 5, 0, 950, 0.62f, 1, 0, 7003 };
    scene(false);
    draw({ thunder, shower, rain }, {});
    Check(shoot("day").first > size_t(W) * H / 40, "a storm shows by day");
    Strike strike = { 0, 2900, -80, true, 4242 }, inside = { 0, 3500, -500, false, 99 };
    scene(true);
    draw({ thunder, shower, rain }, {});
    Check(shoot("night").second == 0, "dark at night");
    draw({ thunder, shower, rain }, { { strike, 1 }, { inside, 0.8f } });
    Check(shoot("bolt").second > size_t(W) * H / 4000, "a bolt lights it");
    scene(false);
    look.dust = true;
    draw({ thunder }, {});
    shoot("dust");
    Check(![&] { float none[StormView::kRows][4] = {}; return StormView::Fill(look, { { 3400, -200, 5, 0, 900, 0.3f, 1, 0, 7004 } }, {}, none); }(), "no drizzle over desert");
    look.dust = false;
    // Under one, the drawn storm gives way to the client's own weather; its bolts stay.
    float rows[StormView::kRows][4] = {};
    Storm over = thunder;
    over.x = 100;
    Check(!StormView::Fill(look, { over }, {}, rows), "none drawn from underneath");
    Check(StormView::Fill(look, { over }, { { strike, 1 } }, rows), "but its bolts");
    // Under a closed sky the others are part of it.
    look.overcast = 1;
    draw({ thunder, shower, rain }, {});
    Check(shoot("overcast").first < size_t(W) * H / 50, "no clouds of their own in a grey sky");
    look.overcast = 0;
    // A hurricane: a wall from afar, nothing drawn from under it, its wall around one in the eye.
    Storm great = { 4200, 300, 5, 0, 2600, 1, 1, .35f, 7010 };
    great.eye = 300;
    draw({ great }, {});
    Check(shoot("hurricane").first > size_t(W) * H / 12, "a hurricane fills the horizon");
    great.x = 1000;
    Check(!StormView::Fill(look, { great }, {}, rows), "none drawn from underneath");
    great.x = 60; great.y = 40;
    draw({ great }, {});
    Check(shoot("eye", 250.0f).first > size_t(W) * H / 8, "its eye has a wall");
    scene(true);
    strike.x = 320; strike.y = -40;
    draw({ over }, { { strike, 1 } });
    shoot("close", 150.0f);

    scene(false);
    uint32_t texel[4];
    auto wait = [&] { Check(device->Read(target, 0, 0, 1, 1, texel), "wait"); };
    auto batch = [&](bool on) {
        double best = 1e9;
        for (int again = 0; again < 8; ++again) {
            wait();
            const auto start = std::chrono::steady_clock::now();
            for (int n = 0; n < 50; ++n) draw({ thunder, shower, rain }, { { strike, 1 } }, on);
            wait();
            best = std::min(best, std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - start).count() / 50);
        }
        return best;
    };
    const double on = batch(true), off = batch(false);
    std::printf("three storms and a bolt at %ux%u: %.3f ms a frame\n", W, H, on - off);
}
