// How the fireflies are laid out, fly and glow (WoW/Source/WorldClient/HD/FireflySwarm.h). No client, no GPU.
#include "WoW/Source/WorldClient/HD/FireflySwarm.h"

#include <cstdio>
#include <cstdlib>

using namespace FireflySwarm;

static void Check(bool pass, const char* message) {
    if (!pass) { std::fprintf(stderr, "FAILED: %s\n", message); std::exit(1); }
}

int main() {
    Check(Night(0.0f) == 1.0f && Night(0.95f) == 1.0f && Night(0.15f) == 1.0f, "out at night");
    Check(Night(0.5f) == 0.0f && Night(0.3f) == 0.0f && Night(0.75f) == 0.0f, "gone by day");
    Check(Night(0.83f) > 0.0f && Night(0.83f) < 1.0f, "dusk is gradual");

    int count[3] = {};
    const float densities[3] = { 0.25f, 1.0f, 3.0f };
    const int reach = static_cast<int>(kReach / kCell);
    for (int d = 0; d < 3; ++d)
        for (int i = -reach; i <= reach; ++i)
            for (int j = -reach; j <= reach; ++j)
                for (int slot = 0; slot < kSlots; ++slot)
                    if (i * i + j * j <= reach * reach && Exists(i, j, slot, densities[d])) ++count[d];
    std::printf("fireflies in reach at density 0.25 / 1 / 3: %d / %d / %d\n", count[0], count[1], count[2]);
    Check(count[1] > 500 && count[0] < count[1] / 2 && count[2] > 2 * count[1], "density sets how many");

    float fastest = 0.0f, slowest = 1e9f, highest = 0.0f, dim = 1.0f, bright = 0.0f;
    const double start = 700000.0;   // a machine up for eight days
    for (int n = 0; n < 200; ++n) {
        const int i = n * 7 - 4000, j = 3000 - n * 3, slot = n % kSlots;
        Fly last = At(i, j, slot, start);
        for (int step = 1; step < 60 * 30; ++step) {
            const Fly fly = At(i, j, slot, start + step / 60.0);
            const float speed = 60.0f * std::sqrt((fly.x - last.x) * (fly.x - last.x) + (fly.y - last.y) * (fly.y - last.y) + (fly.height - last.height) * (fly.height - last.height));
            fastest = std::max(fastest, speed);
            slowest = std::min(slowest, speed);
            highest = std::max(highest, fly.height);
            dim = std::min(dim, fly.glow);
            bright = std::max(bright, fly.glow);
            Check(std::fabs(fly.x - (i + 0.5f) * kCell) <= kWander + kCell / 2 && std::fabs(fly.y - (j + 0.5f) * kCell) <= kWander + kCell / 2, "stays near its anchor");
            Check(fly.height >= kLowest - 1e-3f, "stays over the ground");
            Check(std::fabs(fly.glow - last.glow) < 0.15f, "glow never jumps");
            last = fly;
        }
    }
    std::printf("speed %.2f to %.2f yd/s, height to %.1f yd, glow %.2f to %.2f\n", slowest, fastest, highest, dim, bright);
    Check(slowest < 0.1f && fastest > 1.0f && fastest < 6.0f, "hovers, then darts");
    Check(highest < 3.5f && dim > 0.15f && bright > 0.95f && bright <= 1.0f, "height and glow in range");
}
