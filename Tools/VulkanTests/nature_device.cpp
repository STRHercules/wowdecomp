// The blossoms, butterflies, dragonflies, pollen and leaves on the local GPU, over a painted meadow with a pond and a
// wall: they show where they should and nowhere else. Writes nature_*.ppm to look at. `nature_device 2560 1440` sets the
// size.
#include "Engine/Source/Gx/CGxDeviceVulkan/Vulkan/Context.hpp"
#include "Engine/Source/Gx/CGxDeviceVulkan/Vulkan/Frame.hpp"
#include "Engine/Source/Gx/CGxDeviceVulkan/Vulkan/Log.hpp"
#include "Engine/Source/Gx/CGxDeviceVulkan/Vulkan/Memory.hpp"
#include "Engine/Source/Gx/CGxDeviceVulkan/Vulkan/Texture.hpp"
#include "Engine/Source/Gx/GxEffects.h"
#include "WoW/Source/WorldClient/HD/BirdLife.h"

#include <chrono>
#include <cstdarg>
#include <cstdio>
#include <cstdlib>
#include <string>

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
#include "WoW/Source/WorldClient/HD/Shaders/NatureSpirv.inc"

using namespace NatureLife;

void Check(bool pass, const char* message) {
    if (!pass) { std::fprintf(stderr, "FAILED: %s\n", message); std::exit(1); }
}

constexpr float kEye = 1.9f, kNear = 0.2f, kFar = 1000.0f;
constexpr uint32_t kMost = 2048;
uint32_t W = 1280, H = 720;

// Where in the world the painted meadow is: the camera beside drifts of blossoms of different kinds.
V3 Place() {
    for (int n = 0;; ++n) {
        const float x = (n % 100) * 11.0f, y = (n / 100) * 11.0f;
        const int close = SpeciesAt(x + 7, y - 1, 0), left = SpeciesAt(x + 14, y + 7, 0), right = SpeciesAt(x + 18, y - 8, 0);
        if (BlossomShare(x + 7, y - 1) > .3f && BlossomShare(x + 14, y + 7) > .25f && BlossomShare(x + 18, y - 8) > .2f && close != left && left != right && close != right) return { x, y, 0 };
    }
}
const V3 kPlace = Place();
float inf, per;

struct Picture {
    std::vector<float> z;       // view depth
    std::vector<V3> rgb;
};

// The camera looks along +x, `down` radians below the horizon.
Scene Look(float down, bool night) {
    Scene scene{};
    const V3 ahead = { std::cos(down), 0, -std::sin(down) }, right = { 0, -1, 0 }, up = { std::sin(down), 0, std::cos(down) };
    const V3 axes[3] = { right, up, ahead };
    for (int k = 0; k < 3; ++k) { scene.view[k] = axes[k].x; scene.view[4 + k] = axes[k].y; scene.view[8 + k] = axes[k].z; }
    scene.projection[1] = 1.7f;
    scene.projection[0] = 1.7f * H / W;
    scene.pixels = 1.7f * H / 2;
    scene.toSun = Unit3({ 0.75f, 0.35f, 0.55f });
    scene.ambient = night ? V3{ 0.10f, 0.13f, 0.22f } : V3{ 0.42f, 0.46f, 0.52f };
    scene.diffuse = night ? V3{ 0.06f, 0.08f, 0.14f } : V3{ 0.72f, 0.66f, 0.50f };
    return scene;
}

V3 Project(const Scene& scene, V3 place) {
    const V3 v = scene.View(place);
    return { (v.x / v.z * scene.projection[0] + 1) / 2 * W, (1 - v.y / v.z * scene.projection[1]) / 2 * H, v.z };
}

// Ground, sky, water beyond `pond` yards ahead on the right, a wall on the left.
Picture Paint(const Scene& scene, bool night, bool pond, bool wall) {
    Picture picture{ std::vector<float>(W * H), std::vector<V3>(W * H) };
    const V3 skyLow = night ? V3{ .05f, .07f, .14f } : V3{ .72f, .82f, .90f }, skyHigh = night ? V3{ .01f, .015f, .05f } : V3{ .30f, .52f, .82f };
    for (uint32_t y = 0; y < H; ++y)
        for (uint32_t x = 0; x < W; ++x) {
            const float vx = ((x + .5f) / W * 2 - 1) / scene.projection[0], vy = (1 - (y + .5f) / H * 2) / scene.projection[1];
            const V3 ray = V3{ scene.view[0], scene.view[4], scene.view[8] } * vx + V3{ scene.view[1], scene.view[5], scene.view[9] } * vy + V3{ scene.view[2], scene.view[6], scene.view[10] };
            float z = ray.z < -1e-4f ? -kEye / ray.z : 1e9f;
            V3 rgb = Mix(skyLow, skyHigh, std::clamp(ray.z * 2, 0.0f, 1.0f));
            if (z < 400) {
                const V3 at = ray * z;
                const float n = Unit(int(at.x * 9), int(at.y * 9), 3);
                V3 ground = scene.Lit({ .20f + .06f * n, .29f + .08f * n, .10f }, .6f);
                if (pond && at.y < 1.5f && at.x > 4 && at.x < 16) ground = Mix(skyLow * .75f, skyHigh * .7f, .5f);
                rgb = Mix(ground, skyLow, 1 - std::exp(-z / 160));
            }
            if (wall && ray.y > 0.30f && 9 * ray.z < 2.5f && z > 9) { z = 9; rgb = scene.Lit({ .45f, .42f, .38f }, .5f); }
            picture.z[y * W + x] = z;
            picture.rgb[y * W + x] = rgb;
        }
    return picture;
}

// Tufts of grass, blade by blade, as the client's would stand; blossoms on some of the tips.
void Grow(Picture& picture, const Scene& scene, std::vector<Sprite>& sprites, bool pond, float night, double seconds) {
    for (int i = 5; i < 300; ++i)
        for (int j = -150; j < 150; ++j) {
            const float x = (i + Unit(i, j, 1)) * .22f, y = (j + Unit(i, j, 2)) * .22f;
            if (pond && y < 1.7f && x > 3.8f && x < 16.2f) continue;
            const V3 foot = { x, y, -kEye };
            const V3 at = Project(scene, foot);
            if (at.x < -200 || at.x > W + 200) continue;
            const float tall = .38f + .35f * Unit(i, j, 4);
            for (int blade = 0; blade < 7; ++blade) {
                const float a = Unit(i, j, 10 + blade) * 6.28f, lean = .10f + .22f * Unit(i, j, 20 + blade), h = tall * (.6f + .4f * Unit(i, j, 30 + blade));
                const V3 colour = Mix(scene.Lit(Mix(V3{ .25f, .40f, .12f }, V3{ .50f, .60f, .22f }, Unit(i, j, 40 + blade)), .7f), Mix(V3{ .72f, .82f, .9f }, V3{ .05f, .07f, .14f }, night), 1 - std::exp(-x / 160));
                for (int step = 0; step <= 60; ++step) {
                    const float t = step / 60.0f;
                    const V3 p = Project(scene, foot + V3{ std::cos(a) * lean * t * t, std::sin(a) * lean * t * t, h * t });
                    const float half = .012f * (1 - t) * scene.pixels / p.z + .5f;
                    const int row = int(p.y);
                    if (row < 0 || row >= int(H)) continue;
                    for (int px = std::max(0, int(p.x - half)); px <= std::min(int(W) - 1, int(p.x + half)); ++px)
                        for (int py = row; py < std::min(int(H), row + 1 + int(h / 60 * scene.pixels / p.z)); ++py) {
                            const size_t n = py * W + px;
                            if (picture.z[n] > p.z) { picture.z[n] = p.z; picture.rgb[n] = colour * (.55f + .5f * t); }
                        }
                }
            }
            // The client has some 0.63 plants a square yard, each a tuft of many blades; here there are 20.
            if (Unit(i, j, 701) < BlossomShare(x + kPlace.x, y + kPlace.y) * .63f / 20) PutBlossom(sprites, scene, foot, foot + V3{ .03f, .02f, tall * .95f }, SpeciesAt(x + kPlace.x, y + kPlace.y, Unit(i, j, 702)), Unit(i, j, 703), 1, night, seconds, 1);
        }
}
}

int main(int argc, char** argv) {
    using namespace gxvk::vk;
    if (argc > 2) { W = std::atoi(argv[1]); H = std::atoi(argv[2]); }
    HWND window = CreateWindowExA(0, "STATIC", "Nature", WS_OVERLAPPEDWINDOW, 0, 0, 320, 240, nullptr, nullptr, GetModuleHandleA(nullptr), nullptr);
    Check(window && context::Bring(window) == context::Attempt::Done && memory::Init() && texture::Init(), "hidden Vulkan device");
    texture::Image image{};
    Check(texture::CreateTarget(W, H, 1, false, VK_FORMAT_B8G8R8A8_UNORM, image), "render target");
    frame::SetTarget(&image, 0);
    const float black[4] = {};
    frame::Clear(3, black, nullptr);
    Check(frame::Pass(), "open frame");
    GxEffects::Device* device = GxEffects::Get();
    Check(device, "GxEffects device");
    const float p10 = (kFar + kNear) / (kFar - kNear), p14 = -2 * kFar * kNear / (kFar - kNear);
    inf = (1 + p10) / 2;
    per = p14 / 2;
    auto* target = device->CreateTexture(W, H, GxEffects::Format::BGRA8, true);
    auto* table = device->CreateTexture(kMost, kSpriteRows, GxEffects::Format::RGBA32F, false);
    auto* copy = device->CreateProgram(kCopyFrag, sizeof kCopyFrag, "copy");
    auto* vertex = device->CreateProgram(kNatureVert, sizeof kNatureVert, "nature vertex");
    auto* fragment = device->CreateProgram(kNatureFrag, sizeof kNatureFrag, "nature");
    Check(target && table && copy && vertex && fragment, "textures and programs");

    std::vector<uint32_t> before(W * H), out(W * H);
    std::vector<float> texels(kMost * kSpriteRows * 4);
    GxEffects::Texture *depthTexture = nullptr, *sceneTexture = nullptr;
    auto stage = [&](const Picture& picture) {
        std::vector<float> depth(W * H);
        for (size_t n = 0; n < depth.size(); ++n) {
            depth[n] = picture.z[n] < kFar ? inf + per / picture.z[n] : 1.0f;
            const V3 c = picture.rgb[n];
            const auto byte = [](float v) { return static_cast<uint32_t>(std::clamp(v, 0.0f, 1.0f) * 255 + .5f); };
            before[n] = 0xFF000000 | byte(c.x) << 16 | byte(c.y) << 8 | byte(c.z);
        }
        device->Destroy(depthTexture);
        device->Destroy(sceneTexture);
        const void* depthLevel[] = { depth.data() };
        const void* sceneLevel[] = { before.data() };
        depthTexture = device->CreateFilled(W, H, 1, GxEffects::Format::R32F, depthLevel);
        sceneTexture = device->CreateFilled(W, H, 1, GxEffects::Format::BGRA8, sceneLevel);
        Check(depthTexture && sceneTexture, "scene");
    };
    auto draw = [&](const Scene& scene, std::vector<Sprite>& sprites) {
        Order(sprites);
        if (sprites.size() > kMost) sprites.erase(sprites.begin(), sprites.end() - kMost);
        for (size_t n = 0; n < sprites.size(); ++n)
            for (uint32_t row = 0; row < kSpriteRows; ++row) std::copy_n(reinterpret_cast<const float*>(&sprites[n]) + row * 4, 4, &texels[(row * kMost + n) * 4]);
        const float constants[2][4] = { { scene.projection[0], scene.projection[1], 0, 0 }, { inf, per, 0.99999f, 0 } };
        GxEffects::Pass back;
        back.target = target;
        back.program = copy;
        back.textures[0].texture = sceneTexture;
        GxEffects::Pass pass;
        pass.target = target;
        pass.program = fragment;
        pass.vertexProgram = vertex;
        pass.points = static_cast<uint32_t>(sprites.size()) * 6;
        pass.triangles = true;
        pass.textures[0].texture = table;
        pass.textures[1].texture = depthTexture;
        pass.constants = constants;
        pass.constantRows = 2;
        pass.blend = GxEffects::Blend::Premultiplied;
        pass.writeMask = 7;
        Check(device->Upload(table, texels.data()) && device->Draw(back) && (sprites.empty() || device->Draw(pass)), "draw");
    };
    auto read = [&] { Check(device->Read(target, 0, 0, W, H, out.data()), "readback"); };
    auto save = [&](const char* name) {
        const std::string path = std::string("nature_") + name + ".ppm";
        if (FILE* file = std::fopen(path.c_str(), "wb")) {
            std::fprintf(file, "P6 %u %u 255\n", W, H);
            std::vector<unsigned char> row(W * H * 3);
            for (size_t n = 0; n < out.size(); ++n) { row[n * 3] = (unsigned char)(out[n] >> 16); row[n * 3 + 1] = (unsigned char)(out[n] >> 8); row[n * 3 + 2] = (unsigned char)out[n]; }
            std::fwrite(row.data(), 1, row.size(), file);
            std::fclose(file);
        }
    };
    // Pixels changed within a box around a place.
    auto changed = [&](const Scene& scene, V3 place, float yards) {
        const V3 at = Project(scene, place);
        const int r = std::max(2, int(yards * scene.pixels / at.z));
        int count = 0;
        for (int y = std::max(0, int(at.y) - r); y <= std::min(int(H) - 1, int(at.y) + r); ++y)
            for (int x = std::max(0, int(at.x) - r); x <= std::min(int(W) - 1, int(at.x) + r); ++x) count += (out[y * W + x] ^ before[y * W + x]) != 0;
        return count;
    };

    // Each kind: shows in the open, not behind the wall, not where it is not.
    const Scene level = Look(0, false);
    stage(Paint(level, false, false, true));
    const auto each = [&](int kind, std::vector<Sprite>& sprites, V3 at) {
        const float own = .3f;
        const Tree tree{ {}, 1, 1, 2, { Rgb(0xC06020), Rgb(0xE0A030) }, 5 };
        if (kind == 0) PutBlossom(sprites, level, at - V3{ 0, 0, .4f }, at, 0, own, 1, 0, 0, 1);
        if (kind == 1) PutButterfly(sprites, level, at, { .3f, 1, 0 }, .7f, own, 1);
        if (kind == 2) PutDragonfly(sprites, level, at, Unit3({ .3f, 1, 0 }), own, 1);
        if (kind == 3) PutSpeck(sprites, level, at, false, own, 0, 1);
        if (kind == 4) PutSpeck(sprites, level, at, true, own, 0, 1);
        if (kind == 5) { Falling leaf{}; leaf.opacity = 1; leaf.turn = 1; leaf.rock = .4f; PutLeaf(sprites, level, at, leaf, tree, 0, 1); }
    };
    const char* names[] = { "blossom", "butterfly", "dragonfly", "pollen", "seed", "leaf" };
    for (int kind = 0; kind < 6; ++kind) {
        std::vector<Sprite> sprites;
        const V3 open = { 6, -1, -.2f }, hidden = { 12, 6, -.2f };
        each(kind, sprites, open);
        each(kind, sprites, hidden);
        draw(level, sprites);
        read();
        const int seen = changed(level, open, .3f), behind = changed(level, hidden, .3f), beside = changed(level, open + V3{ 0, 1, 0 }, .3f);
        std::printf("%s: %d pixels, behind the wall %d\n", names[kind], seen, behind);
        Check(seen > (kind == 3 ? 4.0f : 60.0f) * W * H / (2560.0f * 1440.0f) && behind == 0 && beside == 0, names[kind]);
    }

    // Large, one row each: every blossom, coat, leaf and beat, to look at.
    {
        std::vector<Sprite> sprites;
        Picture plain = Paint(level, false, false, false);
        for (V3& c : plain.rgb) c = { .30f, .40f, .24f };
        for (float& z : plain.z) z = 1e9f;
        stage(plain);
        const auto put = [&](float x, float y) { return V3{ 1.9f, -x, y }; };
        for (int n = 0; n < kSpeciesCount; ++n) PutBlossom(sprites, level, put(-.9f + .36f * n, .10f), put(-.9f + .36f * n, .45f), n, .11f + .13f * n, 1, 0, 0, 1);
        for (int n = 0; n < 6; ++n) PutButterfly(sprites, level, put(-.9f + .36f * n, -.02f), Unit3({ .55f, .5f - .2f * n, .9f }), .2f + .18f * n, (n + .5f) / 60, 1);
        const uint32_t leaves[6][2] = { { 0x4A6A22, 0x8A9A3A }, { 0xC87818, 0xE8B030 }, { 0xA03018, 0xD86028 }, { 0x7A4E90, 0xB07AC0 }, { 0x6A5228, 0x9A7A3A }, { 0xD8C0E8, 0xF0E0F8 } };
        for (int n = 0; n < 6; ++n) {
            const Tree tree{ {}, 1, 1, 2, { Rgb(leaves[n][0]), Rgb(leaves[n][1]) }, 5 };
            Falling leaf{};
            leaf.opacity = 1; leaf.mix = .1f + .16f * n; leaf.turn = .4f * n; leaf.rock = 1.1f - .2f * n; leaf.roll = .3f * n + 1.1f;
            PutLeaf(sprites, level, put(-.9f + .36f * n, -.32f), leaf, tree, 0, 1);
        }
        for (int n = 0; n < 3; ++n) PutDragonfly(sprites, level, put(-.8f + .5f * n, -.6f), Unit3({ n - 1.0f, 1, 0 }), (n + .5f) / 40, 1);
        for (int n = 0; n < 3; ++n) PutSpeck(sprites, level, put(.6f + .2f * n, -.6f), n > 0, .3f + .2f * n, n, 1);
        draw(level, sprites);
        read();
        save("kinds");
    }

    // The birds and the hail, large; then flocks in a sky over the wall's land, and a hailstorm.
    {
        using namespace BirdLife;
        std::vector<Sprite> sprites;
        Picture plain = Paint(level, false, false, false);
        for (V3& c : plain.rgb) c = { .60f, .72f, .86f };
        for (float& z : plain.z) z = 1e9f;
        stage(plain);
        const float beats[3] = { .55f, .1f, -.5f };
        for (int bird = 0; bird < 6; ++bird)
            for (int n = 0; n < 3; ++n) {
                const float far1 = kLooks[bird].span * 5.2f;
                PutBird(sprites, level, V3{ far1, (2.5f - bird) * far1 * .33f, (.32f - .32f * n) * far1 }, n == 1 ? V3{ .2f, .3f, 6 } : V3{ 1, .8f, .3f }, n == 2 ? .7f : 0, Bird(bird), beats[n], .5f, 1);
            }
        draw(level, sprites);
        read();
        save("birds");
        size_t shows = 0;
        for (size_t n = 0; n < out.size(); ++n) shows += out[n] != before[n];
        Check(shows > size_t(W) * H / 100, "birds show");

        const Scene up = ::Look(-.22f, false);
        stage(Paint(up, false, false, true));
        sprites.clear();
        const Flock flocks[] = { { 11, Songbird, 24, false, 62, 14, 16, 0 }, { 12, Raptor, 2, false, 70, -26, 30, 0 }, { 13, Goose, 13, true, 190, -30, 78, 1.9f }, { 14, Crow, 9, false, 95, 45, 22, 0 } };
        const double t = 7000;
        for (const Flock& flock : flocks)
            for (int n = 0; n < flock.count; ++n) {
                // The camera is where the flock is now, not in the middle of its loops.
                const V3 centre = flock.wedge ? V3{} : At(flock, 0, t), a = At(flock, n, t), b = At(flock, n, t + .25);
                PutBird(sprites, up, V3{ float(flock.x), float(flock.y), flock.height } + a - centre, (b - a) * 4 + (flock.wedge ? V3{ std::cos(flock.heading), std::sin(flock.heading), 0 } * 15 : V3{}), 0, flock.bird, Beat(flock, n, t), Unit(n, 5, 951), 1);
            }
        draw(up, sprites);
        read();
        save("sky");

        const Scene down = ::Look(.20f, false);
        Picture grey = Paint(down, false, false, false);
        for (V3& c : grey.rgb) c = Mix(c, { .38f, .41f, .44f }, .55f);
        stage(grey);
        sprites.clear();
        for (int n = 0; n < kStones; ++n) {
            const Hailstone stone = HailAt(n, 9000, 0, 0);
            const V3 falls = { 1.5f, -1.0f, -kHailFall };
            V3 at = { stone.x + stone.slide * std::cos(stone.way), stone.y + stone.slide * std::sin(stone.way), .03f + stone.lift - kEye };
            if (stone.fall > 0) at = at - V3{ falls.x, falls.y, 0 } * stone.fall;
            PutHail(sprites, down, at, stone.fall > 0 ? falls : V3{}, Unit(n, 3, 970), stone.opacity);
        }
        draw(down, sprites);
        read();
        save("hail");
        shows = 0;
        for (size_t n = 0; n < out.size(); ++n) shows += out[n] != before[n];
        std::printf("hail: %zu of %d stones in view, %zu pixels\n", sprites.size(), kStones, shows);
        Check(shows > size_t(W) * H / 3000, "hail shows");
    }

    std::vector<Sprite> busiest;
    for (int night = 0; night < 2; ++night)
        for (int pond = 0; pond < 2; ++pond) {
            if (night && pond) continue;
            const Scene scene = Look(.24f, night);
            Picture picture = Paint(scene, night, pond, false);
            std::vector<Sprite> sprites;
            const double t = 5000;
            Grow(picture, scene, sprites, pond, float(night), t);
            stage(picture);
            if (!night) {
                for (int i = 0; i < 12; ++i)
                    for (int j = -8; j < 8; ++j) {
                        if (ButterflyLives(i + 7, j, 3) && !(pond && j < 1)) {
                            const V3 a = ButterflyAt(i + 7, j, t), b = ButterflyAt(i + 7, j, t + .08);
                            PutButterfly(sprites, scene, a - V3{ 28, 0, kEye }, b - a, ButterflyBeat(i + 7, j, t), Unit(i, j, 302), 1);
                        }
                        if (pond && i >= 1 && i < 4 && j < 1 && j > -4 && DragonflyLives(i, j, 2)) {
                            const Darting d = DragonflyAt(i, j, t);
                            PutDragonfly(sprites, scene, d.at - V3{ 0, 0, kEye }, d.heading, Unit(i, j, 405), 1);
                        }
                    }
                for (int n = 0; n < kPollen; ++n) {
                    Speck speck = PollenAt(n, t, 10, 4, 0, 0);
                    speck.at.z -= kEye;
                    PutSpeck(sprites, scene, speck.at, speck.seed, Unit(n, 7, 520), t, speck.opacity);
                }
            }
            const Tree tree{ { 9, 4, -kEye }, 4, 3, 7, { Rgb(0x5C7A26), Rgb(0xC8A038) }, 9 };
            for (int slot = 0; slot < 40; ++slot) {
                Falling leaf = LeafAt(tree, slot, t, .8f, -.6f, .7f);
                const float landed = -leaf.at.z / leaf.speed;
                if (landed > 0) { leaf = LeafAt(tree, slot, t, .8f, -.6f, .7f, landed); leaf.at.z = .03f; }
                PutLeaf(sprites, scene, V3{ leaf.at.x, leaf.at.y, leaf.at.z - kEye }, leaf, tree, Smooth(-.2f, .1f, landed), 1);
            }
            draw(scene, sprites);
            read();
            save(night ? "night" : pond ? "pond" : "meadow");
            std::printf("%s: %zu quads\n", night ? "night" : pond ? "pond" : "meadow", sprites.size());
            Check(sprites.size() > 100, "a scene of them");
            if (night) {
                double sum = 0;
                for (size_t n = 0; n < out.size(); ++n) sum += float(out[n] & 255) - float(before[n] & 255);
                Check(sum > 0, "the night's blossoms glow");
            }
            if (sprites.size() > busiest.size()) busiest = sprites;
        }

    // GPU cost: the busiest scene against nothing, the best of several batches each waited for by a read.
    const Scene scene = Look(.24f, false);
    auto batch = [&](std::vector<Sprite> sprites) {
        double best = 1e9;
        for (int again = 0; again < 8; ++again) {
            uint32_t texel;
            Check(device->Read(target, 0, 0, 1, 1, &texel), "timed read");
            const auto start = std::chrono::steady_clock::now();
            for (int n = 0; n < 50; ++n) draw(scene, sprites);
            Check(device->Read(target, 0, 0, 1, 1, &texel), "timed read");
            best = std::min(best, std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - start).count() / 50);
        }
        return best;
    };
    std::vector<Sprite> none;
    std::printf("%zu quads at %ux%u: %.3f ms a frame with sorting them\n", busiest.size(), W, H, batch(busiest) - batch(none));
}
