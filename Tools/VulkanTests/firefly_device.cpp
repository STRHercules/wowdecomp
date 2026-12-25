// The firefly shaders on the local GPU, over a made-up night meadow with a wall in it: what must light up does, what is
// hidden stays dark. Writes firefly_device.ppm to look at. `firefly_device 2560 1440 1024` sets the size and the most drawn.
#include "Engine/Source/Gx/CGxDeviceVulkan/Vulkan/Context.hpp"
#include "Engine/Source/Gx/CGxDeviceVulkan/Vulkan/Frame.hpp"
#include "Engine/Source/Gx/CGxDeviceVulkan/Vulkan/Log.hpp"
#include "Engine/Source/Gx/CGxDeviceVulkan/Vulkan/Memory.hpp"
#include "Engine/Source/Gx/CGxDeviceVulkan/Vulkan/Texture.hpp"
#include "Engine/Source/Gx/GxEffects.h"
#include "WoW/Source/WorldClient/HD/FireflySwarm.h"

#include <algorithm>
#include <chrono>
#include <cstdarg>
#include <cstdio>
#include <cstdlib>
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
#include "WoW/Source/WorldClient/HD/Shaders/Spirv.inc"

void Check(bool pass, const char* message) {
    if (!pass) { std::fprintf(stderr, "FAILED: %s\n", message); std::exit(1); }
}

struct V4 { float v[4]; };
constexpr float kEye = 2.2f, kWallZ = 14.0f, kNear = 0.2f, kFar = 1000.0f;
}

int main(int argc, char** argv) {
    using namespace gxvk::vk;
    const uint32_t W = argc > 1 ? std::atoi(argv[1]) : 1280, H = argc > 2 ? std::atoi(argv[2]) : 720;
    const size_t most = argc > 3 ? std::atoi(argv[3]) : 1024;
    HWND window = CreateWindowExA(0, "STATIC", "Fireflies", WS_OVERLAPPEDWINDOW, 0, 0, 320, 240, nullptr, nullptr, GetModuleHandleA(nullptr), nullptr);
    Check(window && context::Bring(window) == context::Attempt::Done && memory::Init() && texture::Init(), "hidden Vulkan device");
    // The effects start once a frame is open.
    texture::Image image{};
    Check(texture::CreateTarget(W, H, 1, false, VK_FORMAT_B8G8R8A8_UNORM, image), "render target");
    frame::SetTarget(&image, 0);
    const float black[4] = {};
    frame::Clear(3, black, nullptr);
    Check(frame::Pass(), "open frame");
    GxEffects::Device* device = GxEffects::Get();
    Check(device, "GxEffects device");

    // The engine's projection: OpenGL depth terms; the depth buffer holds them mapped to 0..1.
    const float p5 = 1.5f, p0 = p5 * H / W, p10 = (kFar + kNear) / (kFar - kNear), p14 = -2 * kFar * kNear / (kFar - kNear);
    const float inf = (1 + p10) / 2, per = p14 / 2;
    std::vector<float> depth(W * H);
    std::vector<uint32_t> scene(W * H);
    for (uint32_t y = 0; y < H; ++y)
        for (uint32_t x = 0; x < W; ++x) {
            const float rx = ((x + 0.5f) / W * 2 - 1) / p0, ry = (1 - (y + 0.5f) / H * 2) / p5;
            float z = ry < 0 ? -kEye / ry : 1e9f;
            uint32_t rgb = 0x05070E;
            if (z < kFar) {
                const float n = FireflySwarm::Unit(static_cast<int>(rx * z * 12), static_cast<int>(z * 12), 5);
                rgb = static_cast<uint32_t>(10 + 10 * n) << 16 | static_cast<uint32_t>(16 + 16 * n) << 8 | static_cast<uint32_t>(12 + 8 * n);
            }
            if (rx * kWallZ > 3 && rx * kWallZ < 9 && ry * kWallZ < 3 && z > kWallZ) { z = kWallZ; rgb = 0x16161A; }
            depth[y * W + x] = z < kFar ? inf + per / z : 1.0f;
            scene[y * W + x] = 0xFF000000 | rgb;
        }
    const void* depthLevel[] = { depth.data() };
    const void* sceneLevel[] = { scene.data() };
    auto* depthTexture = device->CreateFilled(W, H, 1, GxEffects::Format::R32F, depthLevel);
    auto* sceneTexture = device->CreateFilled(W, H, 1, GxEffects::Format::BGRA8, sceneLevel);
    auto* target = device->CreateTexture(W, H, GxEffects::Format::BGRA8, true);
    auto* table = device->CreateTexture(1024, 2, GxEffects::Format::RGBA32F, false);
    auto* copy = device->CreateProgram(kCopyFrag, sizeof kCopyFrag, "copy");
    auto* vertex = device->CreateProgram(kFirefliesVert, sizeof kFirefliesVert, "fireflies vertex");
    auto* fragment = device->CreateProgram(kFirefliesFrag, sizeof kFirefliesFrag, "fireflies");
    Check(depthTexture && sceneTexture && target && table && copy && vertex && fragment, "textures and programs");

    std::vector<V4> rows(2048);
    const float constants[3][4] = { { 0, 0, float(W), float(H) }, { p0, p5, 0, 0 }, { inf, per, 0.99999f, 0 } };
    auto draw = [&](uint32_t count) {
        GxEffects::Pass back;
        back.target = target;
        back.program = copy;
        back.textures[0].texture = sceneTexture;
        GxEffects::Pass pass;
        pass.target = target;
        pass.program = fragment;
        pass.vertexProgram = vertex;
        pass.points = count * 6;
        pass.triangles = true;
        pass.textures[0].texture = table;
        pass.textures[1].texture = depthTexture;
        pass.textures[2].texture = sceneTexture;
        pass.constants = constants;
        pass.constantRows = 3;
        pass.blend = GxEffects::Blend::Add;
        pass.writeMask = 7;
        Check(device->Upload(table, rows.data()) && device->Draw(back) && device->Draw(pass), "draw");
    };
    std::vector<uint32_t> out(W * H);
    auto read = [&] { Check(device->Read(target, 0, 0, W, H, out.data()), "readback"); };
    // Green gained at the pixel a view position projects to, averaged over a small square.
    auto gained = [&](float x, float y, float z) {
        const int cx = static_cast<int>((x / z * p0 + 1) / 2 * W), cy = static_cast<int>((1 - y / z * p5) / 2 * H);
        float sum = 0;
        for (int dy = -2; dy <= 2; ++dy)
            for (int dx = -2; dx <= 2; ++dx) {
                const size_t at = (cy + dy) * W + cx + dx;
                sum += float(out[at] >> 8 & 255) - float(scene[at] >> 8 & 255);
            }
        return sum / 25;
    };

    // One over open ground, one behind the wall, one close in front of it.
    auto one = [&](float x, float y, float z) {
        rows[0] = { { x, y, z, 1.0f } };
        rows[1024] = { { 0.75f, 1.0f, 0.28f, FireflySwarm::kLightYards } };
        draw(1);
        read();
    };
    one(-2, -kEye + 1, 8);
    std::printf("open ground: body %.1f, ground below %.1f, 2 yd off %.1f, 6 yd off %.1f\n", gained(-2, -kEye + 1, 8), gained(-2, -kEye, 8), gained(-4, -kEye, 8), gained(4, -kEye, 8));
    Check(gained(-2, -kEye + 1, 8) > 60 && gained(-2, -kEye, 8) > 4, "body and ground light up");
    Check(gained(-4, -kEye, 8) < gained(-2, -kEye, 8) && gained(4, -kEye, 8) == 0, "light falls off and ends");
    one(6, -kEye + 1, 20);
    Check(gained(6, -kEye + 1, 20) == 0, "hidden behind the wall");
    one(6, -kEye + 1, kWallZ - 1);
    std::printf("wall behind one: %.1f\n", gained(6.6f, -kEye + 1.4f, kWallZ));
    Check(gained(6.6f, -kEye + 1.4f, kWallZ) > 2, "lights the wall behind it");
    one(0.3f, -0.2f, 0.5f);     // its reach takes in the camera
    one(0, 0, -1);              // behind the camera: only its light

    // A meadow on flat ground, the camera at the origin looking along +x of the world.
    using namespace FireflySwarm;
    uint32_t count = 0;
    const int cells = static_cast<int>(kReach / kCell) + 1;
    for (int i = 0; i <= cells && count < most; ++i)
        for (int j = -cells; j <= cells; ++j)
            for (int slot = 0; slot < kSlots; ++slot) {
                if (count >= most || !Exists(i, j, slot, most > 1000 && argc > 3 ? 3.0f : 1.0f)) continue;
                const Fly fly = At(i, j, slot, 5000.0);
                const float distance = std::sqrt(fly.x * fly.x + fly.y * fly.y);
                if (distance > kReach || fly.x < 0.5f || std::fabs(fly.y * p0) > fly.x + 3) continue;
                rows[count] = { { fly.y, fly.height - kEye, fly.x, fly.glow * std::exp(-distance / 120.0f) * (1 - Smooth(kReach - kReachFade, kReach, distance)) } };
                rows[1024 + count] = { { fly.colour[0], fly.colour[1], fly.colour[2], kLightYards + (kHaloYards - kLightYards) * Smooth(40, 65, distance) } };
                ++count;
            }
    draw(count);
    read();
    size_t lit = 0;
    for (size_t n = 0; n < out.size(); ++n) lit += (out[n] >> 8 & 255) > (scene[n] >> 8 & 255) + 3;
    Check(count > 100 && lit > out.size() / 200, "a meadow of them");
    if (FILE* file = std::fopen("firefly_device.ppm", "wb")) {
        std::fprintf(file, "P6 %u %u 255\n", W, H);
        for (uint32_t c : out) { const unsigned char rgb[3] = { (unsigned char)(c >> 16), (unsigned char)(c >> 8), (unsigned char)c }; std::fwrite(rgb, 1, 3, file); }
        std::fclose(file);
    }
    // GPU cost: many draws of them against as many of nothing, the best of several batches each waited for by a read.
    auto batch = [&](uint32_t drawn) {
        double best = 1e9;
        for (int again = 0; again < 8; ++again) {
            uint32_t texel;
            Check(device->Read(target, 0, 0, 1, 1, &texel), "timed read");
            const auto start = std::chrono::steady_clock::now();
            for (int n = 0; n < 100; ++n) draw(drawn);
            Check(device->Read(target, 0, 0, 1, 1, &texel), "timed read");
            best = std::min(best, std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - start).count() / 100);
        }
        return best;
    };
    const double all = batch(count);
    for (uint32_t n = 0; n < 1024; ++n) { rows[n] = { { 0, 0, 1000, 0 } }; rows[1024 + n] = {}; }
    const double none = batch(count);
    std::printf("%u fireflies at %ux%u: %.3f ms a frame (%.1f%% of the picture lit)\n", count, W, H, all - none, 100.0 * lit / out.size());
}
