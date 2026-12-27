// The mist's shader on the local GPU, over a valley with a lake: it lies in the hollows and over water, a bank of fog
// rolls in, a blizzard whitens all. Writes mist_*.ppm to look at. `mist_device 2560 1440` sets the size.
#include "Engine/Source/Gx/CGxDeviceVulkan/Vulkan/Context.hpp"
#include "Engine/Source/Gx/CGxDeviceVulkan/Vulkan/Frame.hpp"
#include "Engine/Source/Gx/CGxDeviceVulkan/Vulkan/Log.hpp"
#include "Engine/Source/Gx/CGxDeviceVulkan/Vulkan/Memory.hpp"
#include "Engine/Source/Gx/CGxDeviceVulkan/Vulkan/Texture.hpp"
#include "Engine/Source/Gx/GxEffects.h"
#include "WoW/Source/WorldClient/HD/MistView.h"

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
#include "WoW/Source/WorldClient/HD/Shaders/MistSpirv.inc"
namespace other {
#include "WoW/Source/WorldClient/HD/Shaders/Spirv.inc"
}

void Check(bool pass, const char* message) {
    if (!pass) { std::fprintf(stderr, "FAILED: %s\n", message); std::exit(1); }
}

constexpr int kSide = 128;
constexpr float kStep = 12, kSpan = kSide * kStep, kWater = 4;      // as HdLand.h

// Hills around a valley with a lake; it repeats with the map.
float Ground(float x, float y) {
    const float k = 6.2831853f / kSpan;
    const float valley = std::cos((x - 768) * k) + .8f * std::cos((y - 768) * k);
    return 16 - 13 * valley + 5 * std::sin(x * k * 5 + 1) * std::sin(y * k * 4) + 2.2f * std::sin(x * k * 13) * std::cos(y * k * 11 + 2);
}

float Fast(float x, float y) {
    static const std::vector<float> table = [] { std::vector<float> t(769 * 769); for (int j = 0; j < 769; ++j) for (int i = 0; i < 769; ++i) t[j * 769 + i] = Ground(i * 2.0f, j * 2.0f); return t; }();
    x = std::fmod(std::fmod(x, kSpan) + kSpan, kSpan) / 2; y = std::fmod(std::fmod(y, kSpan) + kSpan, kSpan) / 2;
    const int i = std::min(int(x), 767), j = std::min(int(y), 767);
    const float a = x - i, b = y - j;
    const float* p = &table[j * 769 + i];
    return (p[0] * (1 - a) + p[1] * a) * (1 - b) + (p[769] * (1 - a) + p[770] * a) * b;
}
}

int main(int argc, char** argv) {
    using namespace gxvk::vk;
    using Storms::Smooth;
    const uint32_t W = argc > 1 ? std::atoi(argv[1]) : 640, H = argc > 2 ? std::atoi(argv[2]) : 360;
    HWND window = CreateWindowExA(0, "STATIC", "Mist", WS_OVERLAPPEDWINDOW, 0, 0, 320, 240, nullptr, nullptr, GetModuleHandleA(nullptr), nullptr);
    Check(window && context::Bring(window) == context::Attempt::Done && memory::Init() && texture::Init(), "hidden Vulkan device");
    texture::Image image{};
    Check(texture::CreateTarget(W, H, 1, false, VK_FORMAT_B8G8R8A8_UNORM, image), "render target");
    frame::SetTarget(&image, 0);
    const float black[4] = {};
    frame::Clear(3, black, nullptr);
    Check(frame::Pass(), "open frame");
    GxEffects::Device* device = GxEffects::Get();
    Check(device, "GxEffects device");
    auto* mist = device->CreateProgram(kMistFrag, sizeof kMistFrag, "mist");
    auto* blur = device->CreateProgram(kMistBlurFrag, sizeof kMistBlurFrag, "mist blur");
    auto* copy = device->CreateProgram(other::kCopyFrag, sizeof other::kCopyFrag, "copy");
    auto* target = device->CreateTexture(W, H, GxEffects::Format::BGRA8, true);
    auto* air = device->CreateTexture(W, H, GxEffects::Format::RGBA16F, true);
    const auto texels = StormView::NoiseTexels();
    const void* levels[] = { texels.data() };
    auto* noise = device->CreateFilled(StormView::kNoiseSize, StormView::kNoiseSize, 1, GxEffects::Format::BGRA8, levels);
    auto* land = device->CreateTexture(kSide, kSide, GxEffects::Format::RGBA32F, false);
    Check(mist && blur && copy && target && air && noise && land, "programs and textures");

    // The land's map as HdLand.cpp makes it: height or water, hollow, near water, known.
    std::vector<float> map(kSide * kSide * 4);
    for (int j = 0; j < kSide; ++j) for (int i = 0; i < kSide; ++i) {
        float sum = 0, wet = 0;
        for (int b = -6; b <= 6; ++b) for (int a = -6; a <= 6; ++a) sum += std::max(Ground((i + a + .5f) * kStep, (j + b + .5f) * kStep), kWater);
        for (int b = -2; b <= 2; ++b) for (int a = -2; a <= 2; ++a) wet += Ground((i + a + .5f) * kStep, (j + b + .5f) * kStep) < kWater;
        const float own = Ground((i + .5f) * kStep, (j + .5f) * kStep), z = std::max(own, kWater);
        float* texel = &map[(j * kSide + i) * 4];
        texel[0] = z; texel[1] = Smooth(-.5f, 7, sum / 169 - z); texel[2] = wet / 25; texel[3] = 1;
    }
    Check(device->Upload(land, map.data()), "land");

    const float p5 = 1.7f, p0 = p5 * H / W, perInverse = -0.2f;
    std::vector<uint32_t> ground(W * H), out(W * H);
    std::vector<float> depth(W * H);
    GxEffects::Texture *groundTexture = nullptr, *depthTexture = nullptr;
    MistView::Look look = {};
    float axes[3][3];
    // hour: 0 morning, 1 night, 2 a snowstorm's grey day
    auto scene = [&](float x, float y, float eye, float down, int hour) {
        look = {};
        look.camera[0] = x; look.camera[1] = y; look.camera[2] = std::max(Ground(x, y), kWater) + eye;
        look.span = kSide * kStep;
        look.top = 60;
        const float fogs[3][3] = { { .74f, .72f, .70f }, { .07f, .09f, .15f }, { .62f, .66f, .70f } }, highs[3][3] = { { .38f, .52f, .72f }, { .012f, .018f, .05f }, { .50f, .54f, .60f } }, lights[3][3] = { { 1, .82f, .60f }, { .16f, .20f, .30f }, { .7f, .72f, .75f } };
        std::copy_n(fogs[hour], 3, look.fog);
        std::copy_n(lights[hour], 3, look.light);
        StormView::Row(look.sun, .87f, .43f, .24f, 0);
        const float a[3][3] = { { 0, -1, 0 }, { std::sin(down), 0, std::cos(down) }, { std::cos(down), 0, -std::sin(down) } };
        std::copy_n(&a[0][0], 9, &axes[0][0]);
        for (uint32_t py = 0; py < H; ++py) for (uint32_t px = 0; px < W; ++px) {
            const float rx = ((px + .5f) / W * 2 - 1) / p0, ry = (1 - (py + .5f) / H * 2) / p5;
            float dir[3];
            for (int i = 0; i < 3; ++i) dir[i] = rx * a[0][i] + ry * a[1][i] + a[2][i];
            float z = 1e9f, last = 0;
            for (float t = 1; t < 2200 && (dir[2] < 0 || look.camera[2] + dir[2] * t < 60); last = t, t += std::max(.25f, t * .012f))
                if (look.camera[2] + dir[2] * t < std::max(Fast(float(look.camera[0]) + dir[0] * t, float(look.camera[1]) + dir[1] * t), kWater)) {
                    float low = last, high = t;
                    for (int n = 0; n < 8; ++n) { const float m = (low + high) / 2; (look.camera[2] + dir[2] * m < std::max(Fast(float(look.camera[0]) + dir[0] * m, float(look.camera[1]) + dir[1] * m), kWater) ? high : low) = m; }
                    z = high;
                    break;
                }
            float rgb[3];
            const float up = Smooth(0, .6f, dir[2]);
            for (int i = 0; i < 3; ++i) rgb[i] = fogs[hour][i] + (highs[hour][i] - fogs[hour][i]) * up;
            if (z < 1e8f) {
                const float gx = float(look.camera[0]) + dir[0] * z, gy = float(look.camera[1]) + dir[1] * z, own = Fast(gx, gy);
                const float slope = std::clamp((Fast(gx + 2, gy) - Fast(gx - 2, gy)) * .8f + .8f, .35f, 1.2f), haze = 1 - std::exp(-z / 1500), speck = .85f + .3f * Storms::Noise(gx * .9, gy * .9, 5);
                const float grass[3] = { .27f, .36f, .15f }, snow[3] = { .75f, .78f, .82f };
                for (int i = 0; i < 3; ++i) {
                    const float base = own < kWater ? rgb[i] * .55f + highs[hour][i] * .2f : (hour == 2 ? snow[i] : grass[i]) * slope * speck * (lights[hour][i] * .8f + fogs[hour][i] * .35f);
                    rgb[i] = base * (1 - haze) + fogs[hour][i] * haze;
                }
            }
            uint32_t texel = 0xFF000000u;
            for (int i = 0; i < 3; ++i) texel |= uint32_t(std::clamp(rgb[i], 0.0f, 1.0f) * 255 + .5f) << (16 - 8 * i);
            ground[py * W + px] = texel;
            depth[py * W + px] = z > 1e8f ? 1.0f : 1.0f + perInverse / z;
        }
        // Firs, for the depth of it: at the farthest first is not needed, the nearer wins.
        for (int i = 0; i < 90; ++i) for (int j = 0; j < 90; ++j) {
            const float tx = (i + Storms::Random(i, j, 1)) * kSpan / 90, ty = (j + Storms::Random(i, j, 2)) * kSpan / 90;
            const float dx = tx - float(look.camera[0]), dy = ty - float(look.camera[1]);
            if (Storms::Random(i, j, 3) > .55f || Ground(tx, ty) < kWater + .5f || dx < 14 || std::fabs(dy) < 5 && dx < 60) continue;
            const float tall = 9 + 8 * Storms::Random(i, j, 4);
            const float foot[3] = { dx, dy, Ground(tx, ty) - float(look.camera[2]) };
            float v[3];
            for (int k = 0; k < 3; ++k) v[k] = foot[0] * a[k][0] + foot[1] * a[k][1] + foot[2] * a[k][2];
            const float scale = p5 * H / 2 / v[2], cx = W / 2.0f + v[0] * scale, base = H / 2.0f - v[1] * scale, haze = 1 - std::exp(-v[2] / 1500);
            for (int py = std::max(0, int(base - tall * scale)); py < std::min(int(H), int(base)); ++py) {
                const float up = (base - py) / (tall * scale), half = up < .1f ? .25f : (1 - up) * 3.0f * (.72f + .28f * (1 - std::fmod(up * 7, 1.0f)));
                for (int px = std::max(0, int(cx - half * scale)); px <= std::min(int(W) - 1, int(cx + half * scale)); ++px) {
                    const size_t n = size_t(py) * W + px;
                    if (depth[n] < 1 + perInverse / v[2]) continue;
                    depth[n] = 1 + perInverse / v[2];
                    ground[n] = 0xFF000000u;
                    const float green[3] = { .10f, .17f, .09f };
                    for (int k = 0; k < 3; ++k) ground[n] |= uint32_t(std::clamp((green[k] * (.6f + .5f * up) * (lights[hour][k] + fogs[hour][k] * .4f)) * (1 - haze) + fogs[hour][k] * haze, 0.0f, 1.0f) * 255 + .5f) << (16 - 8 * k);
                }
            }
        }
        device->Destroy(groundTexture);
        device->Destroy(depthTexture);
        const void* g[] = { ground.data() };
        const void* d[] = { depth.data() };
        groundTexture = device->CreateFilled(W, H, 1, GxEffects::Format::BGRA8, g);
        depthTexture = device->CreateFilled(W, H, 1, GxEffects::Format::R32F, d);
        Check(groundTexture && depthTexture, "scene");
    };
    auto draw = [&](const std::vector<GroundMist::Bank>& banks, bool on = true) {
        float rows[MistView::kRows][4] = {};
        const bool any = MistView::Fill(look, banks, rows);
        StormView::Row(rows[0], 0, 0, float(W), float(H));
        StormView::Row(rows[1], 2 / p0, -2 / p5, -1 / p0, 1 / p5);
        StormView::Row(rows[2], 1.0f, perInverse, 0.99999f, 100.0f);
        for (int n = 0; n < 3; ++n) StormView::Row(rows[3 + n], axes[n][0], axes[n][1], axes[n][2], 0);
        GxEffects::Pass pass;
        pass.target = target;
        pass.program = copy;
        pass.textures[0].texture = groundTexture;
        Check(device->Draw(pass), "ground");
        if (!on) return;
        Check(any, "something to draw");
        pass.target = air;
        pass.clear = true;
        pass.program = mist;
        pass.textures[0] = { noise, nullptr, true, true };
        pass.textures[1] = { depthTexture };
        pass.textures[2] = { land, nullptr, true, true };
        pass.constants = rows;
        pass.constantRows = MistView::kRows;
        Check(device->Draw(pass), "mist");
        pass.target = target;
        pass.clear = false;
        pass.program = blur;
        pass.textures[0] = { air };
        pass.textures[2] = {};
        pass.blend = GxEffects::Blend::Premultiplied;
        pass.writeMask = 7;
        Check(device->Draw(pass), "mist blur");
    };
    // The share of the pixels between two distances it changed, and by how much on the mean.
    auto shoot = [&](const char* name) {
        Check(device->Read(target, 0, 0, W, H, out.data()), "readback");
        if (FILE* file = name ? std::fopen((std::string("mist_") + name + ".ppm").c_str(), "wb") : nullptr) {
            std::fprintf(file, "P6 %u %u 255\n", W, H);
            for (uint32_t v : out) { const unsigned char rgb[3] = { (unsigned char)(v >> 16), (unsigned char)(v >> 8), (unsigned char)v }; std::fwrite(rgb, 1, 3, file); }
            std::fclose(file);
        }
    };
    auto share = [&](float from, float to) {
        size_t all = 0, changed = 0;
        for (size_t n = 0; n < out.size(); ++n) {
            const float z = depth[n] >= .99999f ? 1e9f : perInverse / (depth[n] - 1);
            if (z < from || z >= to) continue;
            ++all;
            int most = 0;
            for (int s = 0; s < 24; s += 8) most = std::max(most, std::abs(int(out[n] >> s & 255) - int(ground[n] >> s & 255)));
            changed += most > 5;
        }
        return all ? float(changed) / all : 0;
    };

    // How much far mist differs from one pixel to the next: high where the march's few samples show as a screen of dots.
    auto dots = [&]() {
        double sum = 0;
        size_t all = 0;
        for (size_t n = 0; n + 1 < out.size(); ++n) {
            const float a = perInverse / (std::min(depth[n], .99999f) - 1), b = perInverse / (std::min(depth[n + 1], .99999f) - 1);
            if (a < 150 || std::fabs(a - b) > a * .02f) continue;
            const auto change = [&](size_t at) { return int(out[at] >> 8 & 255) - int(ground[at] >> 8 & 255); };
            sum += std::abs(change(n) - change(n + 1));
            ++all;
        }
        return all ? sum / all : 0;
    };

    // From a hillside over the valley and its lake.
    scene(330, 760, 3, .10f, 0);
    look.mist = 1;
    draw({});
    shoot("morning");
    std::printf("morning mist on %.0f%% of the land, %.1f%% of the sky\n", 100 * share(0, 1e8f), 100 * share(1e8f, 2e9f));
    Check(share(0, 1e8f) > .15f && share(0, 1e8f) < .9f && share(0, 4) == 0, "it lies in the hollows, not on the lens");
    std::printf("far mist differs by %.2f of 255 from one pixel to the next\n", dots());
    Check(dots() < 0.3, "far mist is smooth, not a screen of dots");
    // By the water, at a player's height.
    scene(600, 768, 2, .02f, 0);
    look.mist = 1;
    draw({});
    shoot("lake");
    // A bank comes over the plain at night, and is there.
    const GroundMist::Bank bank = { 640, 700, 300, 1 }, second = { 1050, 1050, 340, .8f };
    scene(225, 760, 2, .02f, 1);
    draw({ bank, second });
    shoot("bank");
    std::printf("a bank on %.0f%% of the land beyond 150 yards, %.1f%% within 25\n", 100 * share(150, 1e8f), 100 * share(0, 25));
    Check(share(150, 1e8f) > .5f && share(0, 25) < .02f, "a bank rolls in, not here yet");
    scene(640, 760, 2, .02f, 0);
    draw({ bank });
    shoot("inside");
    std::printf("inside one, %.0f%% of the land beyond 120 yards\n", 100 * share(120, 1e8f));
    Check(share(120, 1e8f) > .95f, "in the middle of it one does not see far");
    // Under the land nothing.
    look.camera[2] -= 40;
    const float deep = Ground(640, 760) - 38;
    std::fill(depth.begin(), depth.end(), 1 + perInverse / 20.0f);
    Check(deep < 60, "below");
    { const void* d[] = { depth.data() }; device->Destroy(depthTexture); depthTexture = device->CreateFilled(W, H, 1, GxEffects::Format::R32F, d); }
    axes[2][2] = 0; axes[2][0] = 1; axes[1][0] = 0; axes[1][2] = 1;
    draw({ bank });
    shoot(nullptr);
    Check(share(0, 1e8f) == 0, "not in a cave under the fog");
    scene(300, 760, 2, .02f, 2);
    look.haze = .015f;
    draw({});
    shoot("blizzard");
    Check(share(150, 1e8f) > .9f, "a blizzard is white");
    float rows[MistView::kRows][4] = {};
    look.haze = 0;
    Check(!MistView::Fill(look, {}, rows) && !MistView::Fill(look, { { 5000, 5000, 300, 1 } }, rows), "nothing to draw on a clear day");

    uint32_t texel[4];
    auto batch = [&](bool on) {
        double best = 1e9;
        for (int again = 0; again < 8; ++again) {
            Check(device->Read(target, 0, 0, 1, 1, texel), "wait");
            const auto start = std::chrono::steady_clock::now();
            for (int n = 0; n < 50; ++n) draw({ bank, second }, on);
            Check(device->Read(target, 0, 0, 1, 1, texel), "wait");
            best = std::min(best, std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - start).count() / 50);
        }
        return best;
    };
    scene(330, 760, 3, .10f, 0);
    look.mist = 1;
    const double on = batch(true), off = batch(false);
    std::printf("mist and two banks at %ux%u: %.3f ms a frame\n", W, H, on - off);
}
