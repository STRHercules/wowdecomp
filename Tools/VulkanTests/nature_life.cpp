// How the blossoms, butterflies, dragonflies, pollen and leaves of HD/NatureLife.h behave: smooth, near where they live,
// as many as meant. Needs no GPU.
#include "WoW/Source/WorldClient/HD/BirdLife.h"

#include <chrono>
#include <cstdio>
#include <cstdlib>

using namespace NatureLife;

static void Check(bool pass, const char* message) {
    if (!pass) { std::fprintf(stderr, "FAILED: %s\n", message); std::exit(1); }
}
static float Length(V3 v) { return std::sqrt(Dot(v, v)); }

int main() {
    Check(Day(0.5f) == 1 && Day(0.24f) == 0 && Day(0.83f) == 0 && Day(0.0f) == 0, "day");
    Check(FireflySwarm::Night(0.5f) == 0, "blossoms do not glow by day");

    // Butterflies and dragonflies stay by their cell, and never jump.
    int butterflies = 0, dragonflies = 0;
    float fastest = 0, dart = 0, lowest = 9, highest = 0;
    for (int i = -40; i < 40; ++i)
        for (int j = -40; j < 40; ++j) {
            butterflies += ButterflyLives(i, j, 1);
            dragonflies += DragonflyLives(i, j, 1);
            const double t = 3.0e5 + i * 7.1 + j * 0.37;    // after days of play
            const V3 home = { (i + 0.5f) * 4, (j + 0.5f) * 4, 0 };
            const V3 a = ButterflyAt(i, j, t), b = ButterflyAt(i, j, t + 0.02);
            Check(std::fabs(a.x - home.x) < 3.6f && std::fabs(a.y - home.y) < 3.6f, "a butterfly keeps to its meadow");
            lowest = std::min(lowest, a.z);
            highest = std::max(highest, a.z);
            fastest = std::max(fastest, Length(b - a) / 0.02f);
            const Darting c = DragonflyAt(i, j, t);
            Check(std::fabs(c.at.x - home.x) < 4.2f && std::fabs(c.at.y - home.y) < 4.2f && c.at.z > 0.25f, "a dragonfly keeps to its pond");
            for (int step = 0; step < 200; ++step) {
                const Darting d = DragonflyAt(i, j, t + step * 0.02), e = DragonflyAt(i, j, t + step * 0.02 + 0.02);
                dart = std::max(dart, Length(e.at - d.at) / 0.02f);
                Check(Dot(d.heading, e.heading) > 0.5f, "a dragonfly turns, it does not flip");
            }
        }
    std::printf("of 6400 cells %d have a butterfly, %d a dragonfly; butterflies %.2f to %.2f yd up, to %.1f yd/s; darts to %.0f yd/s\n", butterflies, dragonflies, lowest, highest, fastest, dart);
    Check(butterflies > 150 && butterflies < 700 && dragonflies > 1000 && dragonflies < 1900, "how many");
    Check(lowest > 0.2f && highest < 2.6f && fastest < 5 && dart < 40, "how they fly");

    // Pollen moves with the wind and wraps where it cannot be seen.
    float jump = 0;
    int seeds = 0;
    for (int n = 0; n < kPollen; ++n) {
        const Speck a = PollenAt(n, 100, 50.0, -20, 9000.0, -4000), b = PollenAt(n, 100.02, 50.04, -20, 9000.0, -4000);
        seeds += a.seed;
        Check(a.at.z > 0 && a.at.z < 4.6f, "pollen height");
        if (a.opacity > 0.01f && b.opacity > 0.01f) jump = std::max(jump, Length(b.at - a.at));
        Check(Length(b.at - a.at) < 1 || (a.opacity == 0 && b.opacity == 0), "pollen wraps out of sight");
    }
    Check(jump < 0.1f && seeds > 10 && seeds < 80, "pollen drifts");

    // Leaves start in the crown, come down smoothly, and rest.
    Tree tree{ { 100, 200, 30 }, 5, 4, 12, { Rgb(0x507020), Rgb(0x90A040) }, 77 };
    int up = 0, calm = 0, gust = 0;
    for (int slot = 0; slot < 200; ++slot) {
        for (int step = 0; step < 400; ++step) {
            const double t = 1000 + step * 0.1;
            const Falling a = LeafAt(tree, slot, t, 1, 0, 1.2f), b = LeafAt(tree, slot, t + 0.02, 1, 0, 1.2f);
            Check(a.at.z < 12.5f && a.at.x > 100 - 7 && a.at.x < 100 + 34, "a leaf falls from its tree");
            if (a.opacity > 0.05f && b.opacity > 0.05f) Check(Length(b.at - a.at) < 0.12f, "a leaf does not jump");
            up += a.at.z > 0;
            calm += LeafAt(tree, slot, t, 1, 0, 0.3f).opacity > 0;
            gust += LeafAt(tree, slot, t, 1, 0, 0.9f).opacity > 0;
        }
        // On the ground it stays where it touched, whatever the wind.
        const Falling c = LeafAt(tree, slot, 2000, 1, 0, 1.2f, 2.0f), d = LeafAt(tree, slot, 2000.5, 1, 0, 1.2f, 2.5f);
        if (std::fabs(c.mix - d.mix) < 1e-6f) Check(Length(c.at - d.at) < 0.01f, "a leaf lies still");
    }
    std::printf("leaves in the air %.0f%% of the time; %.0f%% of them in calm air, %.0f%% in a gust\n", up / 800.0, calm / 800.0, gust / 800.0);
    Check(up > 20000 && gust > 2 * calm, "more leaves in a gust");
    {
        // Under a wide crown one sees them fall: this many in the air over the 20 yards square around someone there.
        Tree wide{ { 0, 0, 0 }, 16, 12, 24, { Rgb(0x304818), Rgb(0x608030) }, 5 };
        int near = 0;
        const auto start = std::chrono::steady_clock::now();
        for (int step = 0; step < 100; ++step)
            for (int slot = 0; slot < static_cast<int>(LeavesOn(wide)); ++slot) {
                const Falling leaf = LeafAt(wide, slot, 3000 + step * 3.0, .5f, 0, .6f);
                near += leaf.opacity > .5f && leaf.at.z > 0 && std::fabs(leaf.at.x - 4) < 10 && std::fabs(leaf.at.y) < 10;
            }
        std::printf("%.1f leaves in the air around one under a wide crown; %.0f ns each\n", near / 100.0, std::chrono::duration<double, std::nano>(std::chrono::steady_clock::now() - start).count() / (100 * LeavesOn(wide)));
        Check(near > 2000, "leaves fall where one stands under a wide crown");
    }

    for (const char* tree : { "World\\Azeroth\\Elwynn\\PassiveDoodads\\Trees\\ElwynnTreeCanopy01.mdx", "World\\Kalimdor\\Azshara\\PassiveDoodads\\Trees\\Azr_Tree01.mdx",
             "World\\Expansion01\\Doodads\\Terokkar\\Trees\\TerokkarTreeLarge.m2", "World\\Expansion02\\Doodads\\HowlingFjord\\HFjord_Tree_Mid_01.m2", "World\\Kalimdor\\Mulgore\\PassiveDoodads\\Trees\\MullgoreTree01.mdx", "World\\Azeroth\\Stranglethorn\\PassiveDoodads\\Trees\\StranglethornTree01.mdx" })
        Check(Sheds(tree), "leafy trees shed");
    for (const char* tree : { "World\\Expansion01\\Doodads\\Terokkar\\Trees\\TerokkarTreeNoLeaves01.m2", "World\\Kalimdor\\Winterspring\\PassiveDoodads\\Trees\\WinterspringTree01.mdx",
             "World\\Azeroth\\Duskwood\\PassiveDoodads\\Trees\\DuskwoodFallenTree.mdx", "World\\Generic\\Human\\Passive Doodads\\Lamps\\StreetLamp.mdx", "World\\Azeroth\\Elwynn\\PassiveDoodads\\Trees\\ElwynnFirTree01.mdx" })
        Check(!Sheds(tree), "needles, dead wood and lamps do not");
    Check(!Sheds(nullptr), "nor does nothing");
    // A texture half cut out: its leaves' colour, unless that is bark, twigs or snow.
    V3 colours[2];
    std::vector<uint8_t> texels(64 * 64 * 4);
    const auto paint = [&](int b, int g, int r, bool cut) {
        for (int n = 0; n < 64 * 64; ++n) { const int shade = n % 7; texels[n * 4] = uint8_t(b * (6 + shade) / 12); texels[n * 4 + 1] = uint8_t(g * (6 + shade) / 12); texels[n * 4 + 2] = uint8_t(r * (6 + shade) / 12); texels[n * 4 + 3] = cut && n % 2 ? 0 : 255; }
        return LeafTint(texels.data(), 64 * 64, colours);
    };
    Check(std::fabs(paint(20, 60, 200, true) - 0.5f) < 0.01f && colours[1].x > 2 * colours[1].y && colours[1].x > colours[0].x, "red leaves are red");
    Check(paint(40, 120, 60, false) == 0 && paint(200, 205, 200, true) == 0 && paint(230, 200, 170, true) == 0, "no leaves in bark and snow");

    float most = 0, sum = 0;
    for (int i = 0; i < 40000; ++i) { const float share = BlossomShare((i % 200) * 3.0f, (i / 200) * 3.0f); most = std::max(most, share); sum += share; }
    std::printf("blossoms on %.1f%% of the plants, %.0f%% at most\n", sum / 400, most * 100);
    Check(most <= kMostBlossoms && sum / 40000 > 0.08f && sum / 40000 < 0.3f, "blossoms in drifts");

    // Birds: some in most skies, each flies on without a jump, over water gulls and nothing else.
    std::vector<BirdLife::Flock> flocks;
    const auto dry = [](float, float) { return 0.0f; };
    const auto sea = [](float, float) { return 1.0f; };
    int skies = 0, empty = 0, birds = 0, most_ = 0;
    float quickest = 0, slowest = 1e9f, sharpest = 0;
    for (int n = 0; n < 400; ++n) {
        const double t = 1.8e9 + n * 777.0, x = -9000 + n * 811.0, y = 300 + n * 97.0;
        BirdLife::Collect(0, BirdLife::Mild, t, x, y, 1, dry, flocks);
        int here = 0;
        for (const auto& flock : flocks) {
            Check(flock.bird != BirdLife::Gull && flock.bird != BirdLife::Vulture && flock.count > 0 && flock.count < 40 && flock.height > 8, "a flock of the land");
            if (std::hypot(flock.x - x, flock.y - y) < 300) here += flock.count;
            if (n > 40) continue;
            for (int bird = 0; bird < flock.count; ++bird)
                for (int step = 0; step < 200; ++step) {
                    const double at = t + step * .1;
                    V3 a = BirdLife::At(flock, bird, at), b = BirdLife::At(flock, bird, at + .1), c = BirdLife::At(flock, bird, at + .2);
                    const V3 on = flock.wedge ? V3{ std::cos(flock.heading), std::sin(flock.heading), 0 } * 1.5f : V3{};
                    const V3 v = b - a + on, w = c - b + on;
                    const float speed = std::sqrt(Dot(v, v)) * 10;
                    quickest = std::max(quickest, speed);
                    slowest = std::min(slowest, speed);
                    if (speed > 2) sharpest = std::max(sharpest, std::acos(std::clamp(Dot(Unit3(v), Unit3(w)), -1.0f, 1.0f)) * 10);
                }
        }
        ++skies; empty += here == 0; birds += here; most_ = std::max(most_, here);
        BirdLife::Collect(1, BirdLife::Dark, t, x, y, 1, sea, flocks);
        for (const auto& flock : flocks) Check(flock.bird == BirdLife::Gull, "gulls over water");
        BirdLife::Collect(1, BirdLife::Desert, t, x, y, 1, dry, flocks);
        for (const auto& flock : flocks) Check(flock.bird == BirdLife::Vulture, "vultures over deserts");
    }
    std::printf("birds: %.1f within 300 yards, %d at most, none in %.0f%% of the skies; %.1f to %.1f yd/s, turns of %.1f rad/s at most\n", double(birds) / skies, most_, 100.0 * empty / skies, slowest, quickest, sharpest);
    Check(empty < skies / 3 && birds > skies * 5 && most_ < 200 && quickest < 35 && slowest > 0.5f && sharpest < 4, "a sky with birds in it, not full of them");
    // Whatever flock comes into sight or goes does so unseen.
    std::vector<BirdLife::Flock> then;
    int wedges = 0;
    for (int n = 0; n < 20000; ++n) {
        BirdLife::Collect(0, BirdLife::Mild, 1.8e9 + n * .5, -9000, 300, 1, dry, flocks);
        for (int turn = 0; n && turn < 2; ++turn)
            for (const auto& flock : turn ? then : flocks) {
                const auto& others = turn ? flocks : then;
                if (std::none_of(others.begin(), others.end(), [&](const auto& other) { return other.key == flock.key; }))
                    Check(flock.there < .02f || std::hypot(flock.x + 9000, flock.y - 300) > BirdLife::kReach + 150, "no flock blinks");
                wedges += !turn && flock.wedge;
            }
        then = flocks;
    }
    std::printf("geese pass %.1f%% of the time\n", wedges / 200.0);
    Check(wedges > 200 && wedges < 8000, "now and then");
    Check(BirdLife::Awake(.5f) == 1 && BirdLife::Awake(0) == 0 && BirdLife::Awake(.95f) == 0, "by day");

    // Hail: each stone comes down on its place, bounces and lies; none jumps while one can see it.
    int down = 0, seenStones = 0;
    for (int n = 0; n < 200; ++n) {
        NatureLife::Hailstone last = NatureLife::HailAt(n, 5000, 100, 200);
        for (int step = 1; step < 700; ++step) {
            const NatureLife::Hailstone stone = NatureLife::HailAt(n, 5000 + step * .01, 100, 200);
            Check(stone.lift >= 0 && std::fabs(stone.x) <= NatureLife::kHailBox / 2 && std::fabs(stone.y) <= NatureLife::kHailBox / 2, "in its box, over the ground");
            if (stone.fall < last.fall) Check(stone.x == last.x && stone.y == last.y && std::fabs(stone.lift - last.lift) < .2f, "a stone falls on");
            else Check(last.opacity < .02f, "it has melted before the next");
            down += stone.fall < 0; ++seenStones;
            last = stone;
        }
    }
    Check(down > seenStones / 2, "most lie on the ground");
}
