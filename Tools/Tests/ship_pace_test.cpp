// Stand-alone: cl /EHsc /std:c++17 ship_pace_test.cpp && ship_pace_test
#include "../../WoW/Source/Object/ObjectClient/ShipPace.h"
#include <cassert>
#include <cstdio>
#include <algorithm>
// A captain speeds up to 22 over 6 s, sails, then coasts to rest over 4 s; messages every half second.
static void Run(bool pace, float& worst, float& total) {
    ShipPace::Pace p; float x = 0, v = 0, seen = 0, run = 22; worst = total = 0; bool was = false; int last = -10000;
    for (int ms = 1000; ms < 20000; ms += 20) {
        bool key = ms >= 2000 && ms < 12000, fwd = key || v > 1.5f;
        if (key && v == 0) v = 1.5f;
        v = key ? std::min(22.f, v + 22/6.f*.02f) : std::max(0.f, v - 22/4.f*.02f);
        if (!fwd) v = 0;
        x += v * .02f; if (was) seen += run * .02f;
        if (fwd != was || ms - last >= 500) {
            if (pace) run = ShipPace::Next(p, x, 0, ms, fwd, run);
            worst = std::max(worst, std::fabs(x - seen)); total += std::fabs(x - seen); seen = x; last = ms; was = fwd;
        }
    }
    if (pace) assert(run == 22.f);
}
int main() { float a,b,c,d; Run(false,a,b); Run(true,c,d); printf("jump at each message: before worst %.2f total %.1f yd, after worst %.2f total %.1f yd\n",a,b,c,d); assert(c < 1.6f && d < b/4); }
