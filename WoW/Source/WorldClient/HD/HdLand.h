#ifndef WOW_SOURCE_WORLDCLIENT_HD_HDLAND_H
#define WOW_SOURCE_WORLDCLIENT_HD_HDLAND_H

#include <cstdint>

// Not in the original binary. The lie of the land around the camera, coarse and wide: a map of the terrain's height, its
// hollows and its water, for the mist (HdMist.h) to lie on and the birds (BirdLife.h) to fly over. The terrain only: no
// buildings. HdMeadow.h is the fine and narrow one.
namespace HD::Land {

constexpr int32_t kSide = 128;                  // texels a side: a ring the camera moves through
constexpr float kStep = 12.0f;                  // yards a texel
constexpr float kSpan = kSide * kStep;          // it repeats after
constexpr float kReach = kSpan * 0.5f - 4 * kStep;

// Once a frame by each user: looks at some more of it.
void Update();
// kSide * kSide texels, x fastest, texel (i, j) the one at world ((i + 0.5), (j + 0.5)) * kStep and every kSpan from
// there: the height of the ground or the water on it, how much of a hollow it is 0..1, how near water 0..1, 1 if known.
const float (*Texels())[4];
// Changes with the texels.
uint32_t Version();
// The height, smoothed over some 70 yards; false where not known.
bool Smoothed(float x, float y, float& z);
// How much water there is around a place, 0..1.
float Water(float x, float y);
// The highest known ground.
float Top();

}  // namespace HD::Land

#endif
