// Standalone: g++ -std=c++20 -I Extensions/Foundation/src over-deck-tests.cpp && ./a.out
#include "ShipSurfaces.h"
#include <cstdio>
#include <cstdlib>

static void Check(bool ok, const char* what) {
    if (!ok) {
        std::printf("FAILED: %s\n", what);
        std::exit(1);
    }
}

int main() {
    // Where players land when they board hull 9610001.
    const uint32_t hull = 9610001;
    const float x = 0.003f, y = 0.247f, z = 0.637f;
    Check(OverDeck(hull, x, y, z), "standing on deck");
    Check(OverDeck(hull, x, y, z + 1.7f), "top of a jump");
    Check(!OverDeck(hull, x, y, z + 40.0f), "far above the ship");
    Check(!OverDeck(hull, x + 60.0f, y, z), "past the bow");
    Check(!OverDeck(hull, x, y + 60.0f, z), "over the side");
    Check(!OverDeck(1, x, y, z), "not a ship");
    std::puts("over-deck: all checks passed");
}
