#ifndef WOW_SOURCE_WORLDCLIENT_HD_HDMEADOW_H
#define WOW_SOURCE_WORLDCLIENT_HD_HDMEADOW_H

#include <cstdint>

// Not in the original binary. What the ground around the camera is like, in 4-yard cells: where plants grow in the open,
// where still water lies, how high it all is. The fireflies (HdFireflies.h) and the day's small life (HdNature.h) live
// by it. Each cell is looked at once and again now and then, a few a frame.
namespace HD::Meadow {

constexpr float kCell = 4.0f;       // yards
constexpr float kReach = 120.0f;    // yards from the camera the cells hold

struct Cell {
    int32_t i = 0, j = 0;
    bool known = false;
    bool ground = false;                        // the terrain is there: z and the slopes hold
    bool home = false;                          // plants grow here, in the open
    bool pond = false;                          // fresh water over the ground, in the open
    double checked = 0.0;
    double since = 0.0;                         // when it became a home
    float z = 0.0f, slopeX = 0.0f, slopeY = 0.0f;
    float water = -1.0e6f;                      // the water's level

    float GroundAt(float x, float y) const { return z + slopeX * (x - (i + 0.5f) * kCell) + slopeY * (y - (j + 0.5f) * kCell); }
};

// Once a frame by each user, before its cells: a new map forgets them all.
void Begin();
// The cell at (i, j) = floor(world / kCell), within kReach of the camera; null while not looked at yet.
const Cell* At(int32_t i, int32_t j, double now);
// Whether a ground doodad's model is a living plant (ElwGra01, WetFlo05...); not stones, shells and bones, nor what
// grows in the snow.
bool Plant(const char* model);

}  // namespace HD::Meadow

#endif
