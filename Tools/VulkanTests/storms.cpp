// Where the storms are and what they do to a place (WoW/Source/WorldClient/Storms.h). No client, no GPU.
#include "WoW/Source/WorldClient/GroundMist.h"
#include "WoW/Source/WorldClient/Storms.h"

#include <cstdio>
#include <cstdlib>

using namespace Storms;

static void Check(bool pass, const char* message) {
    if (!pass) { std::fprintf(stderr, "FAILED: %s\n", message); std::exit(1); }
}

int main() {
    const double now = 1798300000.0;
    std::vector<Storm> storms, again;

    // A place's weather over months: how much of it is wet, and that it never jumps.
    uint32_t samples = 0, grey = 0, wet = 0, heavy = 0, spells = 0;
    bool was = false;
    for (double t = 0; t < 90 * 86400.0; t += 60) {
        Collect(0, 1.0f, 1.0f, now + t, -9000, 100, kCell, storms);
        const Local here = At(storms, now + t, -9000, 100);
        Check(here.rain >= 0 && here.rain <= 1 && here.gloom >= 0 && here.gloom <= 1, "in range");
        Check(here.rain < 0.02f || here.gloom > 0.02f, "no rain from a clear sky");
        const bool rains = Intensity(here) > 0.27f && here.rain > 0.03f;
        ++samples; grey += here.gloom > 0.5f; wet += rains; heavy += here.rain > 0.7f; spells += rains && !was;
        was = rains;
    }
    std::printf("grey %.1f%% of the time, rain %.1f%%, heavy %.1f%%; a spell of rain lasts %.1f minutes, %.1f a day\n", 100.0 * grey / samples, 100.0 * wet / samples, 100.0 * heavy / samples, double(wet) / spells, spells / 90.0);
    Check(wet > samples * 0.08 && wet < samples * 0.25, "it rains now and then");
    Check(heavy > samples * 0.004 && heavy < wet / 3, "seldom hard");

    float most = 0;
    Local before;
    for (double t = 0; t < 4 * 86400.0; t += 1) {
        Collect(0, 1.0f, 1.0f, now + t, 0, 0, kCell, storms);
        const Local here = At(storms, now + t, 0, 0);
        if (t > 0) most = std::max(most, std::fabs(Intensity(here) - Intensity(before)));
        before = here;
    }
    std::printf("changes at most %.4f a second\n", most);
    Check(most < 0.03f, "it comes and goes gradually");

    // The same storm for everybody: two players apart agree on it, and it travels with the wind.
    uint32_t seen = 0, thunder = 0;
    for (int n = 0; n < 400; ++n) {
        const double t = now + n * 977.0;
        Collect(1, 2.0f, 1.0f, t, 500, -800, 5000, storms);
        Collect(1, 2.0f, 1.0f, t, 1500, 300, 5000, again);
        for (const Storm& a : storms) {
            thunder += a.thunder > 0;
            Check(a.eye > 0 || a.radius * kReach <= kCell, "a storm reaches no further than its neighbours are looked at");
            if (std::hypot(a.x - 1500, a.y - 300) > 4999) continue;
            bool found = false;
            for (const Storm& b : again) found |= b.key == a.key && std::fabs(b.x - a.x) < 1 && std::fabs(b.y - a.y) < 1;
            Check(found, "both see it");
            ++seen;
        }
        Collect(1, 2.0f, 1.0f, t + 10, 500, -800, 5000, again);
        for (const Storm& a : storms) for (const Storm& b : again)
            if (a.key == b.key) Check(std::fabs(b.x - a.x - 10 * a.vx) < 0.5 && std::fabs(b.y - a.y - 10 * a.vy) < 0.5, "it drifts");
        Collect(1, 2.0f, 2.0f, t, 500, -800, 5000, again);
        for (const Storm& a : storms) {
            bool stays = false;
            for (const Storm& b : again) stays |= a.key == b.key;
            Check(stays && again.size() >= storms.size(), "more storms leave the others where they were");
        }
    }
    std::printf("%.1f storms within 5000 yards, %.1f with thunder\n", seen / 400.0, thunder / 400.0);
    Check(seen > 400 && thunder > 40, "there are some");
    Collect(0, 2.0f, 1.0f, now, 500, -800, 5000, storms);
    Collect(1, 2.0f, 1.0f, now, 500, -800, 5000, again);
    Check(storms.empty() || again.empty() || storms[0].key != again[0].key, "each map its own");

    // Hurricanes: seldom, with a calm eye in a ring of rain and wind that goes round it.
    uint32_t gales = 0, hails = 0, all = 0;
    for (double t = 0; t < 400 * 86400.0; t += 120) {
        Collect(0, 1.0f, 1.0f, now + t, -9000, 100, kCell, storms);
        Local here = At(storms, now + t, -9000, 100);
        ++all; gales += here.gale > 0.5f; hails += here.hail > 0.1f;
    }
    std::printf("hail %.2f%% of the time, a hurricane's gale %.2f%%\n", 100.0 * hails / all, 100.0 * gales / all);
    Check(hails > all * 0.001 && hails < all * 0.03 && gales > all * 0.0005 && gales < all * 0.03, "both are rare");
    Storm great = { 0, 0, 5, 0, 3000, 1, 1, 0.35f, 99 };
    great.eye = 300;
    float wettest = 0, jump = 0;
    Local last = At({ great }, now, -5000, 0);
    for (double x = -5000; x <= 5000; x += 5) {
        const Local here = At({ great }, now + (x + 5000) / 5, x, 0);
        jump = std::max({ jump, std::fabs(here.rain - last.rain), std::fabs(here.gale - last.gale) });
        last = here;
        wettest = std::max(wettest, here.rain);
        if (std::fabs(x) < 200) Check(here.rain == 0 && here.gale < 0.1f, "calm in the eye");
        if (std::fabs(x) > 450 && std::fabs(x) < 700) Check(here.rain > 0.9f && here.gale > 0.9f && std::fabs(std::sin(here.heading)) > 0.9f && (std::sin(here.heading) > 0) == (x > 0), "the wind goes round it");
    }
    Check(wettest > 0.95f && jump < 0.06f, "as it passes nothing jumps");
    Local cold = { 1, 0.9f, 0.5f, 0.1f, 0 };
    Season(Kind::Snow, -5, cold);
    Check(cold.gale > 0.9f && cold.hail == 0, "hard snow is a blizzard, without hail");

    // Lightning: only in thunderstorms, inside them, a few a minute.
    Storm storm = { 100, 200, 4, 2, 900, 1, 1, 1, 77 };
    uint32_t strokes = 0, bolts = 0;
    for (int64_t slot = 1000000; slot < 1000400; ++slot) {
        Strike a, b;
        if (!StrikeIn(storm, 1500000.0, slot, a)) continue;
        ++strokes; bolts += a.ground;
        Check(a.at >= slot * kStrikeSlot && a.at < (slot + 1) * kStrikeSlot, "in its slot");
        Storm later = storm;
        later.x += 7 * storm.vx; later.y += 7 * storm.vy;
        Check(StrikeIn(later, 1500007.0, slot, b) && std::fabs(a.x - b.x) < 0.01 && std::fabs(a.y - b.y) < 0.01, "a stroke stays where it struck");
        const double cx = storm.x + storm.vx * (a.at - 1500000.0), cy = storm.y + storm.vy * (a.at - 1500000.0);
        Check(std::hypot(a.x - cx, a.y - cy) <= storm.radius, "from the storm");
        Check(StrikeLight(a.seed, 0.0) == 1.0f && StrikeLight(a.seed, -0.1) == 0.0f && StrikeLight(a.seed, kStrikeSeconds) == 0.0f, "a flash, then dark");
        const Joint top = BoltJoint(a.seed, 0), foot = BoltJoint(a.seed, kChannel - 1);
        Check(top.down == 0 && foot.down == 1 && std::fabs(foot.x) < 0.25f && std::fabs(foot.y) < 0.25f, "from cloud to ground");
        Check(foot.light == 0 && BoltJoint(a.seed, kJoints - 1).light == 0 && BoltJoint(a.seed, kJoints - 1).down < 1.2f, "its pieces end");
    }
    std::printf("%.1f strokes a minute, %.0f%% to the ground\n", strokes / 10.0, 100.0 * bolts / strokes);
    Check(strokes > 80 && strokes < 200, "a few strokes a minute");
    storm.thunder = 0;
    Strike none;
    for (int64_t slot = 0; slot < 200; ++slot) Check(!StrikeIn(storm, 0, slot, none), "no lightning in plain rain");

    // The land decides what falls.
    float rain = 0.5f;
    Check(Falls(15, 0.6f, rain) == Kind::Rain && rain == 0.5f, "rain on wet land");
    Check(Falls(-3, 0.6f, rain) == Kind::Snow && rain == 0.5f, "snow in the cold");
    rain = 0.3f;
    Falls(25, 0.24f, rain);
    Check(rain == 0.0f, "drizzle dries up over dry land");
    rain = 0.3f;
    Check(Falls(30, 0.1f, rain) == Kind::Dust && rain == 0.0f, "nothing in the desert from a shower");
    rain = 1.0f;
    Check(Falls(30, 0.1f, rain) == Kind::Dust && rain > 0.7f, "a dust storm from a big one");
    Check(Falls(20, ZoneHumidity(3523), rain) == Kind::None && rain == 0.0f, "none in the Netherstorm");
    Check(ZoneHumidity(12) < 0.0f, "Elwynn as the table says");
    std::puts("PASS");

    // Mist: in the morning and not at noon, more of it on some days, none in a desert or a gale. The banks roll on
    // without a jump, and over a border of their grid.
    Check(GroundMist::Morning(6.75f / 24) == 1 && GroundMist::Morning(.5f) == 0 && GroundMist::Morning(0) == 0, "in the morning");
    Check(GroundMist::Air(.10f, .1f, 0) == 0 && GroundMist::Air(.65f, .1f, 0) == 1 && GroundMist::Air(.65f, .9f, 0) == 0, "damp, still air");
    double days = 0;
    for (int day = 0; day < 1000; ++day) days += GroundMist::Today(0, now + day * 86400.0);
    std::vector<GroundMist::Bank> banks;
    double night = 0, noon = 0;
    float step = 0, previous = 0;
    for (int n = 0; n < 40000; ++n) {
        const double t = now + n * 60.0;
        GroundMist::Collect(0, .7f, GroundMist::BankHour(4.0f / 24), t, -9000, 100, 600, banks);
        night += GroundMist::At(banks, -9000, 100) > .3f;
        GroundMist::Collect(0, .7f, GroundMist::BankHour(.5f), t, -9000, 100, 600, banks);
        noon += GroundMist::At(banks, -9000, 100) > .3f;
        GroundMist::Collect(0, .7f, 1, now + n * .5, -9000, 100, 600, banks);
        const float here = GroundMist::At(banks, -9000, 100);
        if (n) step = std::max(step, std::fabs(here - previous));
        previous = here;
    }
    std::printf("mist on %.0f%% of the mornings; in a bank of fog %.1f%% of the time before dawn, %.1f%% at noon\n", days / 10, night / 400, noon / 400);
    Check(days > 300 && days < 850 && night > 40000 * .05 && night < 40000 * .5 && noon < night / 4 && step < .05f, "fog comes and goes");
}
