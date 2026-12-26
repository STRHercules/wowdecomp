#ifndef WOW_SOURCE_WORLDCLIENT_HD_HDSTORM_H
#define WOW_SOURCE_WORLDCLIENT_HD_HDSTORM_H

#include "WoW/Source/Ui/Visuals.h"

// Not in the original binary. The rolling storms (WorldClient/StormFronts.h) as they are seen from outside: dark cloud
// and hanging rain on the horizon, the lightning in it and the bolts. One full-screen pass, Vulkan only, and none when
// no storm is in sight. stormDistant 0 turns it off.
namespace HD::StormLayer {

// Draws them onto the world if `pack` is the one in use: before the blossoms and fireflies, for the same reasons.
void World(Visuals::Mode pack);

}  // namespace HD::StormLayer

#endif
