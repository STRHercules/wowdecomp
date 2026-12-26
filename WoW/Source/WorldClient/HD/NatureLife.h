#ifndef WOW_SOURCE_WORLDCLIENT_HD_NATURELIFE_H
#define WOW_SOURCE_WORLDCLIENT_HD_NATURELIFE_H

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <vector>

#include "WoW/Source/WorldClient/HD/FireflySwarm.h"

// Not in the original binary. The day's small life: how butterflies, dragonflies, pollen and falling leaves move, and
// what they and the blossoms on the grass look like as sprites. Pure functions of the place, the wind and the time, as
// the fireflies' (FireflySwarm.h). No client types: Tools/VulkanTests draws them on its own.
namespace NatureLife {

using FireflySwarm::Hash;
using FireflySwarm::kPi;
using FireflySwarm::Smooth;
using FireflySwarm::Unit;

struct V3 { float x = 0.0f, y = 0.0f, z = 0.0f; };
inline V3 operator+(V3 a, V3 b) { return { a.x + b.x, a.y + b.y, a.z + b.z }; }
inline V3 operator-(V3 a, V3 b) { return { a.x - b.x, a.y - b.y, a.z - b.z }; }
inline V3 operator*(V3 a, float s) { return { a.x * s, a.y * s, a.z * s }; }
inline float Dot(V3 a, V3 b) { return a.x * b.x + a.y * b.y + a.z * b.z; }
inline V3 Cross(V3 a, V3 b) { return { a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x }; }
inline V3 Mix(V3 a, V3 b, float t) { return a + (b - a) * t; }
inline V3 Unit3(V3 a) {
    const float length = std::sqrt(Dot(a, a));
    return length > 1.0e-6f ? a * (1.0f / length) : V3{ 0.0f, 0.0f, 1.0f };
}
inline V3 Rgb(uint32_t hex) { return { (hex >> 16 & 255) / 255.0f, (hex >> 8 & 255) / 255.0f, (hex & 255) / 255.0f }; }

// The shapes Nature.frag draws.
enum Kind { Flower, Wing, Leaf, Mote, Seed, DragonBody, DragonWings, Stem, Halo, BirdWing, BirdBody, Stone };

// One quad as the shaders read it: a column of the table.
struct Sprite {
    float at[4];        // view space, kind
    float right[4];     // half its width, view space; opacity
    float up[4];        // half its height; a number of its own, 0..1
    float colour[4];    // lit; how much of it is light rather than surface (0 or 1)
    float second[4];    // lit; the shape's own setting
};
constexpr uint32_t kSpriteRows = sizeof(Sprite) / 16;

// The camera and the light, for the builders. Places are relative to the camera, in world axes (z up).
struct Scene {
    float view[16];         // the engine's: a place times it is in view space, z ahead
    float projection[4];    // _11 _22 _31 _32
    float pixels;           // how many a yard one yard away covers
    V3 toSun;
    V3 ambient, diffuse;

    V3 View(V3 v) const {
        return { v.x * view[0] + v.y * view[4] + v.z * view[8], v.x * view[1] + v.y * view[5] + v.z * view[9], v.x * view[2] + v.y * view[6] + v.z * view[10] };
    }
    V3 Right() const { return { view[0], view[4], view[8] }; }
    V3 Up() const { return { view[1], view[5], view[9] }; }
    // `sun`: how much of the sun reaches it.
    V3 Lit(V3 colour, float sun) const {
        return { std::min(colour.x * (ambient.x + diffuse.x * sun), 1.0f), std::min(colour.y * (ambient.y + diffuse.y * sun), 1.0f), std::min(colour.z * (ambient.z + diffuse.z * sun), 1.0f) };
    }
    // A thin leaf or wing: lit from either side, and through.
    float Thin(V3 normal) const { return 0.4f + 0.6f * std::fabs(Dot(normal, toSun)); }
};

// Adds one to `out` unless the camera cannot see it.
inline void Put(std::vector<Sprite>& out, const Scene& scene, Kind kind, V3 at, V3 right, V3 up, float opacity, float own, V3 colour, float light = 0.0f, V3 second = {}, float setting = 0.0f) {
    const V3 v = scene.View(at);
    if (v.z < 0.25f || opacity <= 0.004f) return;
    const float reach = std::sqrt(Dot(right, right)) + std::sqrt(Dot(up, up));
    const float* p = scene.projection;
    if (std::fabs(v.x * p[0] + v.z * p[2]) > v.z + reach * std::fabs(p[0]) || std::fabs(v.y * p[1] + v.z * p[3]) > v.z + reach * std::fabs(p[1])) return;
    // What is thinner than a pixel keeps a pixel's width and fades instead, or it would flicker.
    const auto widen = [&](V3 axis) {
        const float half = std::sqrt(Dot(axis, axis)) * scene.pixels / v.z;
        if (half >= 0.7f) return axis;
        opacity *= half / 0.7f;
        return axis * (0.7f / std::max(half, 1.0e-3f));
    };
    right = widen(right);
    up = widen(up);
    opacity *= Smooth(0.25f, 0.9f, v.z);    // not in the camera's face
    const V3 r = scene.View(right), u = scene.View(up);
    out.push_back({ { v.x, v.y, v.z, static_cast<float>(kind) }, { r.x, r.y, r.z, opacity }, { u.x, u.y, u.z, own },
        { colour.x, colour.y, colour.z, light }, { second.x, second.y, second.z, setting } });
}

// A thin thing between two points, as wide as it is however one looks at it.
inline void PutRibbon(std::vector<Sprite>& out, const Scene& scene, Kind kind, V3 from, V3 to, float halfWidth, float opacity, float own, V3 colour, V3 second = {}) {
    const V3 middle = (from + to) * 0.5f, half = (to - from) * 0.5f;
    Put(out, scene, kind, middle, Unit3(Cross(half, middle)) * halfWidth, half, opacity, own, colour, 0.0f, second);
}

// Far ones first, as they are drawn over each other; a stem and a halo before their blossom.
inline void Order(std::vector<Sprite>& sprites) {
    const auto key = [](const Sprite& sprite) { return sprite.at[2] + (sprite.at[3] == static_cast<float>(Stem) || sprite.at[3] == static_cast<float>(Halo) ? 0.4f : 0.0f); };
    std::stable_sort(sprites.begin(), sprites.end(), [&](const Sprite& a, const Sprite& b) { return key(a) > key(b); });
}

// By day: butterflies, dragonflies and pollen. `day` is the day's fraction (0 midnight, 0.5 noon): from 6:00 to 7:30, until
// 18:30 to 19:40, when the fireflies come.
inline float Day(float day) { return Smooth(0.25f, 0.3125f, day) * (1.0f - Smooth(0.771f, 0.819f, day)); }

// --- blossoms on the grass -------------------------------------------------------------------------------------------

struct Species { float petals, width; uint32_t petal, centre, night; };     // width: 0 narrow petals .. 0.9 wide
constexpr Species kSpecies[] = {
    { 12, 0.15f, 0xF6F4EC, 0xF2C230, 0x9AD4FF },    // daisy
    { 4, 0.90f, 0xDE3A24, 0x2C1A18, 0xFF6A58 },     // poppy
    { 5, 0.65f, 0x5F8FF0, 0xF6DE6A, 0x4AA0FF },     // forget-me-not
    { 6, 0.20f, 0x9A62DC, 0xF0E2FF, 0xB478FF },     // star violet
    { 5, 0.85f, 0xF8CF2A, 0xD8861A, 0xFFD060 },     // buttercup
    { 8, 0.55f, 0xF084B8, 0xF4C840, 0xFF7CC8 },     // cosmos
};
constexpr int32_t kSpeciesCount = sizeof kSpecies / sizeof kSpecies[0];

// The share of the plants at a place that carry a blossom: they grow in drifts, with a stray one between.
constexpr float kMostBlossoms = 0.45f;
inline float BlossomShare(float x, float y) {
    return kMostBlossoms * (0.05f + 0.95f * Smooth(0.30f, 0.95f, FireflySwarm::Clump(static_cast<int32_t>(std::floor(x * 0.5f)), static_cast<int32_t>(std::floor(y * 0.5f)))));
}

// A drift is mostly of one kind.
inline int32_t SpeciesAt(float x, float y, float chance) {
    if (chance > 0.55f) return static_cast<int32_t>((chance - 0.55f) / 0.45f * kSpeciesCount) % kSpeciesCount;
    return static_cast<int32_t>(Hash(static_cast<int32_t>(std::floor(x / 13.0f)), static_cast<int32_t>(std::floor(y / 13.0f)), 41) % kSpeciesCount);
}

// foot and head relative to the camera; `own` tells it from the others, `sun` 0..1 is not shaded, `night` 0..1 its glow.
inline void PutBlossom(std::vector<Sprite>& out, const Scene& scene, V3 foot, V3 head, int32_t species, float own, float sun, float night, double seconds, float opacity) {
    const Species& kind = kSpecies[species];
    const float spin = own * 2.0f * kPi, size = 0.085f + 0.045f * (own * 7.0f - std::floor(own * 7.0f));
    if (Dot(head, head) < 35.0f * 35.0f) PutRibbon(out, scene, Stem, Mix(foot, head, 0.3f), head, 0.009f, opacity, own, scene.Lit({ 0.34f, 0.50f, 0.16f }, 0.6f * sun));
    // It looks up, and enough toward the camera never to be a line.
    const V3 normal = Unit3(V3{ 0.30f * std::cos(spin), 0.30f * std::sin(spin), 0.55f } - Unit3(head) * 0.75f);
    const V3 side = Unit3(Cross(normal, V3{ std::cos(spin * 3.0f), std::sin(spin * 3.0f), 0.1f }));
    const float pulse = night * (0.80f + 0.20f * static_cast<float>(std::sin(seconds * 0.7 + spin * 5.0f)));
    const V3 light = Rgb(kind.night);
    const auto glowing = [&](V3 lit, float much) { return V3{ std::min(lit.x + light.x * much, 1.0f), std::min(lit.y + light.y * much, 1.0f), std::min(lit.z + light.z * much, 1.0f) }; };
    if (pulse > 0.0f) Put(out, scene, Halo, head, scene.Right() * (size * 4.5f), scene.Up() * (size * 4.5f), opacity * std::min(pulse, 1.0f), own, light * (0.20f * std::max(pulse, 1.0f)), 1.0f);
    Put(out, scene, Flower, head, side * size, Cross(normal, side) * size, opacity, own, glowing(scene.Lit(Rgb(kind.petal), 0.75f * sun), 0.55f * pulse), 0.0f,
        glowing(scene.Lit(Rgb(kind.centre), 0.75f * sun), 0.75f * pulse), kind.petals + kind.width);
}

// --- butterflies ----------------------------------------------------------------------------------------------------

constexpr float kButterflyReach = 60.0f;
struct Coat { uint32_t wing, edge; };
constexpr Coat kCoats[] = {
    { 0xF08A1E, 0x1C1410 }, { 0xF6F3E2, 0x8E9088 }, { 0x3C8CF0, 0x141C34 }, { 0xF8DC4A, 0x2A2214 }, { 0xC23A28, 0x1A1216 }, { 0xB884E8, 0x3A2450 },
};

// Which of the cells (FireflySwarm::kCell) have one of their own.
inline bool ButterflyLives(int32_t i, int32_t j, float density) { return Unit(i, j, 301) < 0.11f * density * FireflySwarm::Clump(i, j); }

// Where it is: world x and y, z over the ground.
inline V3 ButterflyAt(int32_t i, int32_t j, double seconds) {
    const auto unit = [&](uint32_t n) { return Unit(i, j, 310 + n); };
    const auto wave = [&](float rate, uint32_t n) { return static_cast<float>(std::sin(seconds * rate + unit(n) * 2.0f * kPi)); };
    // Wide lazy loops with a flutter on top that never quite repeats.
    return { (i + 0.5f) * FireflySwarm::kCell + 2.4f * wave(0.31f + 0.2f * unit(0), 1) + 0.9f * wave(1.13f + 0.5f * unit(2), 3) + 0.16f * wave(4.1f, 4),
        (j + 0.5f) * FireflySwarm::kCell + 2.4f * wave(0.27f + 0.2f * unit(5), 6) + 0.9f * wave(0.97f + 0.5f * unit(7), 8) + 0.16f * wave(3.7f, 9),
        1.25f + 0.45f * wave(0.53f + 0.2f * unit(10), 11) + 0.22f * wave(2.3f, 12) + 0.07f * wave(7.9f, 13) };
}

// How far the wings are up from flat, radians: beats, and a glide now and then.
inline float ButterflyBeat(int32_t i, int32_t j, double seconds) {
    const float phase = Unit(i, j, 330) * 2.0f * kPi;
    const float glide = Smooth(0.55f, 0.85f, static_cast<float>(std::sin(seconds * 0.9 + phase)));
    const float beat = 0.35f + 0.95f * static_cast<float>(std::sin(seconds * (30.0 + 10.0 * Unit(i, j, 331)) + phase));
    return beat + (0.25f - beat) * glide;
}

inline void PutButterfly(std::vector<Sprite>& out, const Scene& scene, V3 at, V3 heading, float beat, float own, float opacity) {
    const Coat& coat = kCoats[static_cast<int32_t>(own * 60.0f) % (sizeof kCoats / sizeof kCoats[0])];
    const float span = 0.15f + 0.04f * own;
    const V3 along = Unit3(V3{ heading.x, heading.y, std::clamp(heading.z, -0.6f, 0.6f) * 0.5f + 0.25f * std::sqrt(heading.x * heading.x + heading.y * heading.y) });
    const V3 across = Unit3(Cross(V3{ 0.0f, 0.0f, 1.0f }, along)), top = Cross(along, across);
    for (float side : { -1.0f, 1.0f }) {
        const V3 wing = across * (side * std::cos(beat)) + top * std::sin(beat);
        const float sun = scene.Thin(Cross(wing, along));
        Put(out, scene, Wing, at + wing * (span * 0.5f), wing * (span * 0.5f), along * (span * 0.72f), opacity, own, scene.Lit(Rgb(coat.wing), sun), 0.0f, scene.Lit(Rgb(coat.edge), sun));
    }
    PutRibbon(out, scene, Stem, at - along * (span * 0.45f), at + along * (span * 0.5f), 0.009f, opacity, own, scene.Lit({ 0.12f, 0.09f, 0.07f }, 0.7f));
}

// --- dragonflies ----------------------------------------------------------------------------------------------------

constexpr float kDragonflyReach = 60.0f;
constexpr uint32_t kDragonBodies[] = { 0x2C8CE8, 0x2CB85A, 0xD03A2C, 0x20B8B0 };

inline bool DragonflyLives(int32_t i, int32_t j, float density) { return Unit(i, j, 401) < 0.22f * density; }

struct Darting { V3 at, heading; };     // world x and y, z over the water

// It hangs at a spot, then darts to the next.
inline Darting DragonflyAt(int32_t i, int32_t j, double seconds) {
    const double period = 1.7 + 1.6 * Unit(i, j, 402), beat = seconds / period + Unit(i, j, 403);
    const int32_t hop = static_cast<int32_t>(static_cast<int64_t>(std::floor(beat)) & 0xFFFFFF);
    const float part = static_cast<float>(beat - std::floor(beat));
    const auto spot = [&](int32_t n) {
        const uint32_t salt = 410 + 3 * (static_cast<uint32_t>(n) & 0xFFFFFF);
        return V3{ (i - 0.5f + 2.0f * Unit(i, j, salt)) * FireflySwarm::kCell, (j - 0.5f + 2.0f * Unit(i, j, salt + 1)) * FireflySwarm::kCell, 0.35f + 0.9f * Unit(i, j, salt + 2) };
    };
    const V3 from = spot(hop), to = spot(hop + 1), last = from - spot(hop - 1);
    const float go = Smooth(0.62f, 0.92f, part);        // turns to where it will go, then goes
    const float turn = Smooth(0.45f, 0.62f, part);
    const float old = std::atan2(last.y, last.x);
    const float round = std::remainder(std::atan2(to.y - from.y, to.x - from.x) - old, 2.0f * kPi);
    const float angle = old + round * turn;
    const auto hover = [&](float rate, uint32_t n) { return 0.035f * static_cast<float>(std::sin(seconds * rate + Unit(i, j, 404 + n) * 2.0f * kPi)); };
    return { Mix(from, to, go) + V3{ hover(3.1f, 0), hover(2.7f, 1), hover(4.3f, 2) }, { std::cos(angle), std::sin(angle), 0.0f } };
}

inline void PutDragonfly(std::vector<Sprite>& out, const Scene& scene, V3 at, V3 heading, float own, float opacity) {
    const V3 body = scene.Lit(Rgb(kDragonBodies[static_cast<int32_t>(own * 40.0f) % 4]), 0.9f);
    const V3 across = Unit3(Cross(V3{ 0.0f, 0.0f, 1.0f }, heading));
    // The wings lie flat, tipped toward the camera enough to be seen from the bank.
    const V3 flat = Unit3(heading - V3{ 0.0f, 0.0f, 1.0f } * (0.45f * (Dot(heading, at) > 0.0f ? -1.0f : 1.0f)));
    Put(out, scene, DragonWings, at + heading * 0.055f, across * 0.17f, flat * 0.085f, opacity * 0.6f, own, scene.Lit({ 0.86f, 0.94f, 1.0f }, 0.9f), 0.0f, scene.Lit({ 0.16f, 0.18f, 0.2f }, 0.9f));
    PutRibbon(out, scene, DragonBody, at - heading * 0.15f, at + heading * 0.11f, 0.018f, opacity, own, body, scene.Lit({ 0.08f, 0.09f, 0.10f }, 0.9f));
}

// --- pollen and dandelion seeds -------------------------------------------------------------------------------------

constexpr int32_t kPollen = 260;
constexpr float kPollenBox = 44.0f;     // yards: they fill a box around the camera that the wind moves through

struct Speck { V3 at; float opacity; bool seed; };      // x and y relative to the camera, z over the ground

// drift: how far the wind has carried the air, yards; eye: the camera in the world.
inline Speck PollenAt(int32_t n, double seconds, double driftX, double driftY, double eyeX, double eyeY) {
    const auto unit = [&](uint32_t k) { return Unit(n, 7, 500 + k); };
    const auto wave = [&](float rate, uint32_t k) { return static_cast<float>(std::sin(seconds * rate + unit(k) * 2.0f * kPi)); };
    const auto wrap = [](double v) { return static_cast<float>(v - std::floor(v / kPollenBox) * kPollenBox) - kPollenBox * 0.5f; };
    const float light = 0.7f + 0.6f * unit(0);       // lighter ones go faster
    Speck speck;
    speck.at.x = wrap(unit(1) * kPollenBox + driftX * light - eyeX) + 0.35f * wave(0.6f + 0.4f * unit(2), 3);
    speck.at.y = wrap(unit(4) * kPollenBox + driftY * light - eyeY) + 0.35f * wave(0.5f + 0.4f * unit(5), 6);
    speck.at.z = 0.35f + 3.4f * unit(7) * unit(7) + 0.3f * wave(0.35f + 0.3f * unit(8), 9);
    const float off = std::sqrt(speck.at.x * speck.at.x + speck.at.y * speck.at.y);
    speck.opacity = 1.0f - Smooth(kPollenBox * 0.36f, kPollenBox * 0.48f, off);
    speck.seed = unit(10) < 0.14f;
    return speck;
}

inline void PutSpeck(std::vector<Sprite>& out, const Scene& scene, V3 at, bool seed, float own, double seconds, float opacity) {
    // Against the sun they shine.
    const float toward = std::max(Dot(Unit3(at), scene.toSun), 0.0f);
    const float shine = toward * toward * toward;
    if (seed) {
        const float roll = 0.35f * static_cast<float>(std::sin(seconds * 0.8 + own * 40.0f));
        const V3 right = scene.Right() * std::cos(roll) + scene.Up() * std::sin(roll), up = scene.Up() * std::cos(roll) - scene.Right() * std::sin(roll);
        Put(out, scene, Seed, at, right * 0.045f, up * 0.055f, opacity * (0.75f + 0.25f * shine), own, scene.Lit({ 1.0f, 0.99f, 0.95f }, 0.8f + 0.5f * shine));
    } else {
        const float size = 0.010f + 0.007f * own;
        Put(out, scene, Mote, at, scene.Right() * size, scene.Up() * size, opacity * (0.35f + 0.65f * shine), own, scene.Lit({ 1.0f, 0.93f, 0.66f }, 0.8f + 0.7f * shine));
    }
}

// --- falling leaves -------------------------------------------------------------------------------------------------

constexpr float kTreeReach = 70.0f;
constexpr float kLeafReach = 50.0f;     // farther off a leaf is a pixel or two
constexpr double kLeafRest = 5.0;       // seconds it lies on the ground

struct Tree {
    V3 base;                // world
    float radius;           // of the crown, yards
    float low, high;        // the crown, over the base
    V3 colours[2];          // leaves lie between them
    int32_t own;
};

// How many leaves a tree has on their way at most: as many over each yard of ground under a wide crown as a narrow one.
inline float LeavesOn(const Tree& tree) { return std::clamp(1.3f * tree.radius * tree.radius, 16.0f, 700.0f); }

// Whether a doodad's model is, by its name, a tree that sheds leaves: not one with needles or palm fronds, and not dead
// wood. What colour they are its own texture tells (LeafTint), whichever trees a map or a patch brings.
inline bool Sheds(const char* model) {
    static constexpr const char* kOther[] = {
        "fallen", "fir", "lamp", "tlight", "dead", "death", "stump", "log", "burn", "blasted", "root", "noleaves", "baretree", "palm", "oasis", "coral",
        "spooky", "sign", "snow", "hut", "tent", "house", "trunk", "torn", "_thorn", "treethorn", "bush", "web", "portal", "broken", "warning", "banner", "smoke", "ashtree",
        "pinetree", "treepine", "silverpine", "wintertree", "wintersmall", "wintermid", "winterspring", "ironforgetree", "stormpeaks", "grizzlyhills_tree", "plaguelandtree", "bristlecone",
        "infected", "scourge", "mushroom", "zangar", "floating", "decor",
    };
    char path[260];
    size_t n = 0;
    for (; model && model[n] && n + 1 < sizeof path; ++n) path[n] = static_cast<char>(model[n] >= 'A' && model[n] <= 'Z' ? model[n] + 32 : model[n]);
    path[n] = 0;
    const char* file = std::strrchr(path, '\\');
    file = file ? file + 1 : path;
    if (!std::strstr(file, "tree") && !std::strstr(file, "canopy") && !std::strstr(file, "aspen0")) return false;
    for (const char* other : kOther) if (std::strstr(file, other)) return false;
    return true;
}

// The leaves in one of a tree's textures (BGRA, four bytes a texel): its darker and its lighter ones. Returns how much
// of the texture they fill; 0 when it has none: it is bark, bare twigs, or covered in snow.
inline float LeafTint(const uint8_t* texels, uint32_t count, V3 out[2]) {
    std::vector<uint32_t> solid;        // brightness above, texel below
    for (uint32_t n = 0; n < count; ++n) {
        const uint8_t* t = texels + n * 4;
        if (t[3] > 200) solid.push_back(static_cast<uint32_t>(t[0] + t[1] + t[2]) << 20 | n);
    }
    const float share = count ? static_cast<float>(solid.size()) / count : 0.0f;
    if (solid.size() < 30 || share > 0.93f || count > 1u << 20) return 0.0f;       // nothing cut out: bark
    std::sort(solid.begin(), solid.end());
    const auto mean = [&](size_t from, size_t to) {
        V3 sum;
        for (size_t n = from; n < to; ++n) {
            const uint8_t* t = texels + (solid[n] & 0xFFFFF) * 4;
            sum = sum + V3{ t[2] / 255.0f, t[1] / 255.0f, t[0] / 255.0f };
        }
        return sum * (1.0f / std::max<size_t>(to - from, 1));
    };
    out[0] = mean(solid.size() / 5, solid.size() / 2 + 1);
    out[1] = mean(solid.size() / 2, solid.size());
    const float high = std::max({ out[1].x, out[1].y, out[1].z }), low = std::min({ out[1].x, out[1].y, out[1].z });
    const bool grey = high - low < 0.17f * high, frost = out[1].z >= high && high > 0.5f && out[1].x < 0.85f;
    return (grey && out[1].x < 0.9f) || frost ? 0.0f : share;
}

struct Falling {
    V3 at;                  // world x and y, z over the tree's base, below it once past it
    float speed;            // yards a second down
    float opacity;
    float mix;              // between the tree's colours
    float turn, rock, roll; // its attitude, radians
};

// wind: yards a second it is carried; busy 0..1: how many of the leaves are falling; landed: seconds since it touched
// the ground, where it stays.
inline Falling LeafAt(const Tree& tree, int32_t slot, double seconds, float windX, float windY, float busy, float landed = 0.0f) {
    const float speed = 0.9f + 0.6f * Unit(tree.own, slot, 601);
    const double period = (tree.high + 2.0) / speed + kLeafRest + 6.0 * Unit(tree.own, slot, 602);
    const double beat = seconds / period + Unit(tree.own, slot, 603);
    const uint32_t salt = 610 + 8 * static_cast<uint32_t>(static_cast<int64_t>(std::floor(beat)) & 0xFFFFFF);
    const auto unit = [&](uint32_t n) { return Unit(tree.own, slot, salt + n); };
    const float age = static_cast<float>((beat - std::floor(beat)) * period) - landed;
    Falling leaf{};
    leaf.opacity = Smooth(0.0f, 0.6f, age + landed) * Smooth(-0.06f, 0.06f, busy - unit(5));
    if (leaf.opacity <= 0.0f) return leaf;      // most of a crown's: spare them the rest
    const float around = unit(0) * 2.0f * kPi, out = tree.radius * std::sqrt(unit(1));
    const float sway = 0.45f + 0.35f * unit(2), rate = 1.5f + 0.9f * unit(3);
    leaf.at.x = tree.base.x + out * std::cos(around) + windX * age + sway * std::cos(around * 5.0f) * std::sin(age * rate);
    leaf.at.y = tree.base.y + out * std::sin(around) + windY * age + sway * std::sin(around * 5.0f) * std::sin(age * rate);
    // It falls slowest at the ends of each swing.
    leaf.at.z = tree.low + (tree.high - tree.low) * unit(4) - speed * age + 0.16f * std::sin(2.0f * age * rate);
    leaf.speed = speed;
    leaf.mix = unit(6);
    leaf.turn = around * 3.0f + age * (0.5f + 1.4f * unit(7));
    leaf.rock = 0.95f * std::cos(age * rate);
    leaf.roll = age * (0.6f + 1.2f * unit(2));
    return leaf;
}

// `lying` 0 in the air .. 1 flat on the ground.
inline void PutLeaf(std::vector<Sprite>& out, const Scene& scene, V3 at, const Falling& leaf, const Tree& tree, float lying, float opacity) {
    const float rock = leaf.rock * (1.0f - lying) + 0.12f * lying, roll = (1.0f - lying) * leaf.roll;
    const V3 along = { std::cos(leaf.turn) * std::cos(rock), std::sin(leaf.turn) * std::cos(rock), std::sin(rock) };
    const V3 flat = Unit3(Cross(along, V3{ 0.0f, 0.0f, 1.0f })), top = Cross(flat, along);
    const V3 across = flat * std::cos(roll) + top * std::sin(roll);
    const float size = 0.15f + 0.08f * leaf.mix;
    V3 own = Mix(tree.colours[0], tree.colours[1], leaf.mix);
    // Green ones have often turned before they fall; in the crown's own green none would show against it.
    if (own.y >= own.x && own.y > own.z) own = Mix(own * 1.3f, V3{ 1.0f, 0.76f, 0.20f }, 0.9f * Smooth(0.2f, 0.7f, leaf.mix));
    const V3 colour = scene.Lit(own, scene.Thin(Cross(along, across)));
    Put(out, scene, Leaf, at, across * (size * 0.62f), along * size, opacity * leaf.opacity, leaf.mix, colour, 0.0f, colour * 0.62f);
}

// --- hail ------------------------------------------------------------------------------------------------------------

constexpr int32_t kStones = 1100;                // at its hardest
constexpr float kHailBox = 28.0f;               // yards a side, about the camera
constexpr float kHailFall = 17.0f;              // yards a second
constexpr float kHailDrop = 12.0f;              // yards over the ground it comes into sight at
constexpr double kHailRest = 2.6;               // seconds on the ground

struct Hailstone {
    float x, y;         // where it lands, from the camera
    float fall;         // seconds until it does; below 0: since
    float lift;         // over the ground, yards
    float slide;        // how far it has bounced on, yards, towards `way`
    float way;
    float opacity;
};

// The n-th stone now. It lands at a place of the world, which the box wraps about the camera.
inline Hailstone HailAt(int32_t n, double seconds, double eyeX, double eyeY) {
    const double falling = kHailDrop / kHailFall, period = falling + kHailRest;
    const double beat = seconds / period + Unit(n, 0, 960);
    const int32_t turn = static_cast<int32_t>(std::fmod(std::floor(beat), 1048576.0));
    const auto place = [&](uint32_t salt, double eye) {
        const double at = Unit(n, turn, salt) * kHailBox - eye;
        return static_cast<float>(at - std::floor(at / kHailBox + 0.5) * kHailBox);
    };
    Hailstone stone = {};
    stone.x = place(961, eyeX);
    stone.y = place(962, eyeY);
    stone.way = Unit(n, turn, 963) * 2.0f * kPi;
    stone.fall = static_cast<float>(falling - (beat - std::floor(beat)) * period);
    stone.opacity = 1.0f - Smooth(kHailBox * 0.36f, kHailBox * 0.5f, std::sqrt(stone.x * stone.x + stone.y * stone.y));
    if (stone.fall > 0.0f) {
        stone.lift = stone.fall * kHailFall;
        return stone;
    }
    // Two bounces, the second a third of the first; then it lies and melts.
    const float since = -stone.fall, first = 0.30f + 0.16f * Unit(n, turn, 964), second = first * 0.55f;
    const auto arc = [](float t, float length) { return 4.9f * t * (length - t); };
    stone.lift = since < first ? arc(since, first) : since < first + second ? arc(since - first, second) : 0.0f;
    stone.slide = 1.1f * std::min(since, first + second);
    stone.opacity *= 1.0f - Smooth(static_cast<float>(kHailRest) * 0.6f, static_cast<float>(kHailRest), since);
    return stone;
}

// at: from the camera. falls: its way and speed while it falls, or no length once it has landed.
inline void PutHail(std::vector<Sprite>& out, const Scene& scene, V3 at, V3 falls, float own, float opacity) {
    const float half = 0.022f + 0.022f * own;
    const V3 colour = scene.Lit({ 0.86f, 0.91f, 0.97f }, 0.7f);
    if (Dot(falls, falls) > 0.0f) PutRibbon(out, scene, Stone, at - falls * 0.011f, at + falls * 0.011f, half * 0.42f, 0.70f * opacity, own, colour);
    else Put(out, scene, Stone, at, scene.Right() * half, scene.Up() * half, opacity, own, colour);
}

}  // namespace NatureLife

#endif
