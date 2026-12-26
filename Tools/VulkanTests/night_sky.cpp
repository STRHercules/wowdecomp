// What is in the night sky, where and when (WoW/Source/WorldClient/HD/NightSky.h). No client, no GPU.
#include "WoW/Source/WorldClient/HD/NightSky.h"

#include <cstdio>
#include <cstdlib>

using namespace NightSky;

static void Check(bool pass, const char* message) {
    if (!pass) { std::fprintf(stderr, "FAILED: %s\n", message); std::exit(1); }
}

static bool IsUnit(Vec v) { return std::fabs(Dot(v, v) - 1.0f) < 1e-3f; }

int main() {
    Check(Night(0.0f) == 1.0f && Night(22.0f / 24) == 1.0f && Night(4.0f / 24) == 1.0f, "all out at night");
    Check(Night(0.5f) == 0.0f && Night(19.5f / 24) == 0.0f && Night(6.0f / 24) == 0.0f, "none by day");
    Check(Night(20.75f / 24) > 0.2f && Night(20.75f / 24) < 0.8f, "dusk is gradual");

    // The sky turns about the pole from east to west, without a jump at midnight.
    const Frame now = Turned(9000.9), later = Turned(9000.9 + 1.0 / 24);
    Check(std::fabs(Dot(now.x, now.y)) < 1e-5f && std::fabs(Dot(now.x, now.z)) < 1e-5f && IsUnit(now.x) && IsUnit(now.y) && IsUnit(now.z), "axes at right angles");
    const Vec turned = { now.x.y * now.y.z - now.x.z * now.y.y, now.x.z * now.y.x - now.x.x * now.y.z, now.x.x * now.y.y - now.x.y * now.y.x };
    Check(Dot(turned, now.z) > 0.999f, "not mirrored");
    Check(now.z.x > 0.7f && now.z.z > 0.6f && Dot(now.z, later.z) > 0.99999f, "the pole stands in the north");
    for (float a = 0; a < 360; a += 10) {
        const Vec star = Celestial(a, 0), before = now.ToWorld(star), after = later.ToWorld(star);
        if (before.z > 0.5f) Check(after.y > before.y, "stars high in the south move west");
    }
    Check(Dot(Turned(9000.99999).x, Turned(9001.00001).x) > 0.99999f, "no jump at midnight");
    Check(Dot(Turned(9000.0).x, Turned(9091.0).x) < 0.2f, "another season, another sky");

    const Catalogue sky = MakeCatalogue();
    std::printf("%u stars, %zu lines\n", sky.stars, sky.sprites.size() - sky.stars);
    Check(sky.stars > kFieldStars && sky.sprites.size() <= kColumns * (kTableRows / 3), "fits the table");
    uint32_t bright = 0, inBand = 0;
    for (uint32_t n = 0; n < sky.stars; ++n) {
        const Sprite& s = sky.sprites[n];
        Check(IsUnit(s.head) && s.headRadius > 0 && s.headRadius < 0.15f && s.colour[0] > 0 && s.colour[2] > 0 && s.colour[0] <= 1 && s.colour[1] <= 1 && s.colour[2] <= 1, "star in range");
        bright += s.headRadius > 0.07f;
        inBand += std::fabs(Dot(s.head, GalacticPole())) < 0.22f;
    }
    std::printf("%u bright ones, %.0f%% near the Milky Way (22%% if even)\n", bright, 100.0 * inBand / sky.stars);
    Check(bright > 50 && bright < 400 && inBand > sky.stars * 0.28, "few bright stars, more along the Milky Way");
    for (size_t n = sky.stars; n < sky.sprites.size(); ++n) Check(sky.sprites[n].twinkle < 0 && IsUnit(sky.sprites[n].head) && IsUnit(sky.sprites[n].tail), "line");
    for (const Constellation& c : Constellations())
        for (const auto& [from, to] : c.lines) Check(from < (int)c.stars.size() && to < (int)c.stars.size() && from != to, c.name);
    // On any night of the year some constellation is well up at 22:00.
    for (int day = 0; day < 365; ++day) {
        int up = 0;
        for (const Constellation& c : Constellations()) up += Turned(9000 + day + 22.0 / 24).ToWorld(Celestial(c.ascension, c.declination)).z > 0.5f;
        Check(up >= 2, "two constellations up");
    }

    // A day of shooting stars.
    const double start = 1798000000.0;
    int fell = 0;
    bool last = false;
    Vec before = {};
    for (int step = 0; step < 86400 * 20; ++step) {
        Sprite s;
        const bool on = Meteor(start + step / 20.0, 1.0f, s);
        if (on) {
            Check(IsUnit(s.head) && IsUnit(s.tail) && s.colour[1] >= 0 && s.colour[1] < 2, "shooting star in range");
            if (last) Check(Dot(before, s.head) > 0.99f, "flies without a jump");
            before = s.head;
        }
        fell += on && !last;
        last = on;
    }
    std::printf("%d shooting stars a day, one each %.0f s\n", fell, 86400.0 / fell);
    Check(fell > 2500 && fell < 4000, "how many fall");
    Sprite none;
    for (int step = 0; step < 100000; ++step) Check(!Meteor(start + step / 10.0, 0.0f, none), "none at 0");

    int nights = 0, runs = 0;
    float was = 0;
    for (int hour = 0; hour < 24 * 3650; ++hour) {
        const float light = CometLight(20000 + hour / 24.0);
        nights += light > 0 && hour % 24 == 0;
        runs += light > 0 && was == 0;
        was = light;
    }
    std::printf("comets in ten years: %d, on %d nights\n", runs, nights);
    Check(runs >= 78 && runs <= 83 && nights > runs * 8 && nights < runs * 10, "a comet every 45 days for 9 nights");
    Sprite comet[kCometSprites];
    Comet(20010.0, 1.0f, comet);
    for (const Sprite& s : comet) Check(IsUnit(s.head) && IsUnit(s.tail) && s.headRadius > 0, "comet in range");
}
