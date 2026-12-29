// Self-check of the inn camera's collision: cl /std:c++17 /EHsc InnCollideTest.cpp && InnCollideTest
#include "../InnCollide.h"
#include <cstdio>
#include <cstdlib>
using namespace InnCollide;

static void Check(bool ok, const char* what) {
    std::printf("%s  %s\n", ok ? "ok  " : "FAIL", what);
    if (!ok) std::exit(1);
}
static void Quad(World& w, V a, V b, V c, V d) { w.tris.push_back(MakeTri(a, b, c)); w.tris.push_back(MakeTri(a, c, d)); }

int main() {
    const float r = 0.25f;
    World w;     // a 10 x 10 x 5 room with a thin wall at x = 2 that ends at y = 0
    w.rooms.push_back({ { -5, -5, 0 }, { 5, 5, 5 } });
    Quad(w, { -5, -5, 0 }, { 5, -5, 0 }, { 5, 5, 0 }, { -5, 5, 0 });
    Quad(w, { 2, -5, 0 }, { 2, 0, 0 }, { 2, 0, 5 }, { 2, -5, 5 });

    V p = Move(w, { 0, -3, 2 }, { 100, 0, 0 }, r);
    Check(p.x < 2 - r + 0.02f && p.x > 1.5f, "a huge move stops at the wall");
    p = Move(w, { 3, -3, 2 }, { -3, 0, 0 }, r);
    Check(p.x > 2 + r - 0.02f, "the wall also stops from its other side");
    p = Move(w, { 1, -3, 2 }, { 2, 2, 0 }, r);
    Check(p.x < 2 && p.y > -1.5f, "slides along the wall");
    p = Move(w, { 0, 1, 2 }, { 3, 0, 0 }, r);
    Check(p.x > 2.9f, "passes beside the wall");
    p = Move(w, { 0, -3, 2 }, { 0, 0, -10 }, r);
    Check(p.z > r - 0.02f, "stays above the floor");
    p = Move(w, { 0, 3, 2 }, { 0, 50, 0 }, r);
    Check(p.y <= 5, "an open side does not lead out of the rooms");
    V walk{ 0, -3, 2 };
    for (int i = 0; i < 2000; i++) walk = Move(w, walk, { 0.05f, 0.001f * static_cast<float>(i % 7 - 3), -0.02f }, r);
    Check(walk.x < 2 && walk.z > 0, "pushing into a corner for a long time does not leak");
    Check(FreePart(w, { 0, -3, 2 }, { 4, -3, 2 }) < 0.51f && FreePart(w, { 0, -3, 2 }, { 4, -3, 2 }) > 0.49f, "sight line stops at the wall");
    Check(FreePart(w, { 0, 1, 2 }, { 4, 1, 2 }) == 1.0f, "free sight line");
    w.tris.push_back(MakeTri({ 1, 1, 1 }, { 1, 1, 1 }, { 1, 1, 1 }));
    p = Move(w, { 0, 1, 1 }, { 3, 0, 0 }, r);
    Check(std::isfinite(p.x) && std::isfinite(p.y), "a triangle without area does no harm");
}
