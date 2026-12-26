// The night sky's shaders on the local GPU, over a dark dome with hills in front: stars show, the hills hide them.
// Writes night_sky_*.ppm to look at. `night_sky_device 2560 1440` sets the size.
#include "Engine/Source/Gx/CGxDeviceVulkan/Vulkan/Context.hpp"
#include "Engine/Source/Gx/CGxDeviceVulkan/Vulkan/Frame.hpp"
#include "Engine/Source/Gx/CGxDeviceVulkan/Vulkan/Log.hpp"
#include "Engine/Source/Gx/CGxDeviceVulkan/Vulkan/Memory.hpp"
#include "Engine/Source/Gx/CGxDeviceVulkan/Vulkan/Texture.hpp"
#include "Engine/Source/Gx/GxEffects.h"
#include "WoW/Source/WorldClient/HD/NightSky.h"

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
#include "WoW/Source/WorldClient/HD/Shaders/NightSkySpirv.inc"
namespace other {
#include "WoW/Source/WorldClient/HD/Shaders/Spirv.inc"
}

void Check(bool pass, const char* message) {
    if (!pass) { std::fprintf(stderr, "FAILED: %s\n", message); std::exit(1); }
}
}

int main(int argc, char** argv) {
    using namespace gxvk::vk;
    using namespace NightSky;
    const uint32_t W = argc > 1 ? std::atoi(argv[1]) : 1280, H = argc > 2 ? std::atoi(argv[2]) : 720;
    HWND window = CreateWindowExA(0, "STATIC", "Night sky", WS_OVERLAPPEDWINDOW, 0, 0, 320, 240, nullptr, nullptr, GetModuleHandleA(nullptr), nullptr);
    Check(window && context::Bring(window) == context::Attempt::Done && memory::Init() && texture::Init(), "hidden Vulkan device");
    texture::Image image{};
    Check(texture::CreateTarget(W, H, 1, false, VK_FORMAT_B8G8R8A8_UNORM, image), "render target");
    frame::SetTarget(&image, 0);
    const float black[4] = {};
    frame::Clear(3, black, nullptr);
    Check(frame::Pass(), "open frame");
    GxEffects::Device* device = GxEffects::Get();
    Check(device, "GxEffects device");

    auto* nebula = device->CreateProgram(kNebulaFrag, sizeof kNebulaFrag, "map");
    auto* vertex = device->CreateProgram(kNightSpriteVert, sizeof kNightSpriteVert, "sprites vertex");
    auto* fragment = device->CreateProgram(kNightSpriteFrag, sizeof kNightSpriteFrag, "sprites");
    auto* sky = device->CreateProgram(kNightSkyFrag, sizeof kNightSkyFrag, "sky");
    auto* copy = device->CreateProgram(other::kCopyFrag, sizeof other::kCopyFrag, "copy");
    auto* target = device->CreateTexture(W, H, GxEffects::Format::BGRA8, true);
    auto* map = device->CreateTexture(2048, 1024, GxEffects::Format::RGBA16F, true);
    auto* table = device->CreateTexture(kColumns, kTableRows, GxEffects::Format::RGBA32F, false);
    auto* moving = device->CreateTexture(16, 3, GxEffects::Format::RGBA32F, false);
    Check(nebula && vertex && fragment && sky && copy && target && map && table && moving, "programs and textures");
    uint32_t texel[4];
    auto wait = [&] { Check(device->Read(target, 0, 0, 1, 1, texel), "wait"); };
    auto ms = [](auto from) { return std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - from).count(); };
    wait();
    auto from = std::chrono::steady_clock::now();
    const float zero[1][4] = {};
    GxEffects::Pass bake;
    bake.constants = zero;
    bake.constantRows = 1;
    bake.target = map;
    bake.program = nebula;
    Check(device->Draw(bake), "bake");
    wait();
    const double first = ms(from);
    from = std::chrono::steady_clock::now();
    Check(device->Draw(bake), "bake");
    wait();
    std::printf("map made in %.1f ms, %.1f ms again\n", first, ms(from));
    from = std::chrono::steady_clock::now();
    const Catalogue made = MakeCatalogue();
    std::printf("catalogue made in %.1f ms\n", ms(from));
    auto fill = [&](GxEffects::Texture* into, const Sprite* sprites, size_t count, uint32_t columns, uint32_t rows) {
        std::vector<float> texels(columns * rows * 4);
        for (size_t n = 0; n < count; ++n)
            for (size_t part = 0; part < 3; ++part)
                std::copy_n(reinterpret_cast<const float*>(&sprites[n]) + part * 4, 4, &texels[((n / columns * 3 + part) * columns + n % columns) * 4]);
        Check(device->Upload(into, texels.data()), "table");
    };
    fill(table, made.sprites.data(), made.sprites.size(), kColumns, kTableRows);

    const float p5 = 1.0f / std::tan(32.0f * kDegree), p0 = p5 * H / W;
    std::vector<uint32_t> ground(W * H), out(W * H);
    std::vector<float> depth(W * H);
    float c[11][4] = {};
    GxEffects::Texture *groundTexture = nullptr, *depthTexture = nullptr;
    // Looks toward a compass bearing (0 north, 90 east) and up.
    auto look = [&](float bearing, float up) {
        const float b = bearing * kDegree, e = up * kDegree;
        const Vec ahead = { std::cos(b) * std::cos(e), -std::sin(b) * std::cos(e), std::sin(e) };
        const Vec right = { -std::sin(b), -std::cos(b), 0 };
        const Vec top = { -std::cos(b) * std::sin(e), std::sin(b) * std::sin(e), std::cos(e) };
        const Vec rows[3] = { right, top, ahead };
        for (int n = 0; n < 3; ++n) { c[3 + n][0] = rows[n].x; c[3 + n][1] = rows[n].y; c[3 + n][2] = rows[n].z; }
        for (uint32_t y = 0; y < H; ++y)
            for (uint32_t x = 0; x < W; ++x) {
                const float rx = ((x + 0.5f) / W * 2 - 1) / p0, ry = (1 - (y + 0.5f) / H * 2) / p5;
                const Vec dir = Unit(right * rx + top * ry + ahead);
                const float hill = 0.05f + 0.02f * std::sin(std::atan2(dir.y, dir.x) * 9) + 0.012f * std::sin(std::atan2(dir.y, dir.x) * 23);
                const bool land = dir.z < hill;
                const float low = std::exp(-std::max(dir.z, 0.0f) * 3.5f);
                depth[y * W + x] = land ? 0.9f : 1.0f;
                ground[y * W + x] = land ? 0xFF040506 : 0xFF000000 | uint32_t(5 + 12 * low) << 16 | uint32_t(8 + 20 * low) << 8 | uint32_t(20 + 34 * low);
            }
        device->Destroy(groundTexture);
        device->Destroy(depthTexture);
        const void* a[] = { ground.data() };
        const void* d[] = { depth.data() };
        groundTexture = device->CreateFilled(W, H, 1, GxEffects::Format::BGRA8, a);
        depthTexture = device->CreateFilled(W, H, 1, GxEffects::Format::R32F, d);
        Check(groundTexture && depthTexture, "scene");
    };
    auto frameOf = [&](const Frame& f) {
        const Vec axes[3] = { f.x, f.y, f.z };
        for (int n = 0; n < 3; ++n) { c[6 + n][0] = axes[n].x; c[6 + n][1] = axes[n].y; c[6 + n][2] = axes[n].z; }
    };
    auto draw = [&](double days, bool lines, const Sprite* extra, uint32_t extras, float stars = 1, float gas = 1) {
        const float rows[][4] = { { 0, 0, float(W), float(H) }, { 2 / p0, -2 / p5, -1 / p0, 1 / p5 }, { float(W), float(H), 0.999f, 5 } };
        std::copy_n(&rows[0][0], 12, &c[0][0]);
        c[9][0] = c[9][1] = 0; c[9][2] = float(W); c[9][3] = float(H);
        c[10][0] = stars; c[10][1] = gas; c[10][2] = 0.5f * H * p5 * kDegree;
        frameOf(Turned(days));
        GxEffects::Pass pass;
        pass.target = target;
        pass.program = copy;
        pass.textures[0].texture = groundTexture;
        Check(device->Draw(pass), "ground");
        pass.constants = c;
        pass.constantRows = 11;
        pass.blend = GxEffects::Blend::Add;
        pass.writeMask = 7;
        pass.textures[1].texture = depthTexture;
        pass.program = sky;
        pass.textures[0] = { map, nullptr, true, true };
        Check(device->Draw(pass), "sky");
        pass.program = fragment;
        pass.vertexProgram = vertex;
        pass.triangles = true;
        pass.textures[0] = { table };
        pass.points = 6 * uint32_t(lines ? made.sprites.size() : made.stars);
        Check(device->Draw(pass), "stars");
        if (extras) {
            fill(moving, extra, extras, 16, 3);
            frameOf({ { 1, 0, 0 }, { 0, 1, 0 }, { 0, 0, 1 } });
            pass.textures[0] = { moving };
            pass.points = 6 * extras;
            Check(device->Draw(pass), "moving");
        }
    };
    auto shoot = [&](const char* name) {
        Check(device->Read(target, 0, 0, W, H, out.data()), "readback");
        if (FILE* file = std::fopen((std::string("night_sky_") + name + ".ppm").c_str(), "wb")) {
            std::fprintf(file, "P6 %u %u 255\n", W, H);
            for (uint32_t v : out) { const unsigned char rgb[3] = { (unsigned char)(v >> 16), (unsigned char)(v >> 8), (unsigned char)v }; std::fwrite(rgb, 1, 3, file); }
            std::fclose(file);
        }
        size_t lit = 0, wrong = 0;
        for (size_t n = 0; n < out.size(); ++n) {
            lit += (out[n] >> 8 & 255) > (ground[n] >> 8 & 255) + 40;
            wrong += depth[n] < 0.95f && (out[n] ^ ground[n]) & 0xFFFFFF;
        }
        std::printf("%s: %.2f%% bright\n", name, 100.0 * lit / out.size());
        Check(wrong == 0, "the hills hide the sky");
        return lit;
    };

    const double night = 9125.0 + 23.0 / 24;
    look(180, 38);
    draw(night, false, nullptr, 0);
    Check(shoot("south") > W * H / 2000, "stars show");
    draw(night, true, nullptr, 0);
    shoot("south_lines");
    // The brightest star of the first constellation in view is where the projection says.
    const Frame turned = Turned(night);
    uint32_t seen = 0;
    draw(night, false, nullptr, 0, 1, 0);
    Check(device->Read(target, 0, 0, W, H, out.data()), "readback");
    for (const Constellation& k : Constellations()) {
        const Vec w = turned.ToWorld(StarOf(k, k.stars[0]));
        const float vx = w.x * c[3][0] + w.y * c[3][1] + w.z * c[3][2], vy = w.x * c[4][0] + w.y * c[4][1] + w.z * c[4][2], vz = w.x * c[5][0] + w.y * c[5][1] + w.z * c[5][2];
        const int x = int((vx / vz * p0 + 1) / 2 * W), y = int((1 - vy / vz * p5) / 2 * H);
        if (vz < 0.1f || x < 2 || y < 2 || x > int(W) - 3 || y > int(H) - 3 || w.z < 0.3f) continue;
        uint32_t most = 0;
        for (int dy = -2; dy <= 2; ++dy) for (int dx = -2; dx <= 2; ++dx) most = std::max(most, out[(y + dy) * W + x + dx] >> 8 & 255);
        Check(most > 110, k.name);
        ++seen;
    }
    Check(seen > 0, "a constellation in view");
    look(0, 45);
    Sprite extra[16];
    Comet(20010.0, 1.0f, extra);
    for (uint32_t n = 0; n < kCometSprites; ++n) { extra[n].head = turned.ToWorld(extra[n].head); extra[n].tail = turned.ToWorld(extra[n].tail); }
    // Look at it.
    const Vec at = extra[0].head;
    look(std::atan2(-at.y, at.x) / kDegree, std::max(std::asin(at.z) / kDegree - 8, 28.0f));
    draw(night, false, extra, kCometSprites);
    shoot("comet");
    look(100, 40);
    uint32_t meteors = 0;
    for (double t = 1798000000; meteors < 12; t += 8.0 / 7) {
        Sprite s;
        const Vec ahead = { c[5][0], c[5][1], c[5][2] };
        if (Meteor(t, 1, s) && Dot(s.head, ahead) > 0.8f && s.colour[1] > 0.4f) extra[meteors++] = s;
    }
    draw(night + 0.1, false, extra, meteors);
    shoot("meteors");

    // GPU cost of all of it against the bare copy.
    look(180, 38);
    auto batch = [&](bool all) {
        double best = 1e9;
        for (int again = 0; again < 8; ++again) {
            wait();
            const auto start = std::chrono::steady_clock::now();
            for (int n = 0; n < 50; ++n) {
                if (all) { draw(night, true, nullptr, 0); continue; }
                GxEffects::Pass pass;
                pass.target = target;
                pass.program = copy;
                pass.textures[0].texture = groundTexture;
                Check(device->Draw(pass), "bare");
            }
            wait();
            best = std::min(best, ms(start) / 50);
        }
        return best;
    };
    const double all = batch(true), bare = batch(false);
    std::printf("night sky at %ux%u: %.3f ms a frame\n", W, H, all - bare);
}
