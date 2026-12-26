#ifndef WOW_SOURCE_WORLDCLIENT_HD_HDNATURE_H
#define WOW_SOURCE_WORLDCLIENT_HD_HDNATURE_H

#include "WoW/Source/Ui/Visuals.h"

// Not in the original binary. Small life for both visual packs: blossoms on the tips of the grass that glow a little at
// night, butterflies over meadows, dragonflies over ponds, pollen and dandelion seeds on the wind, leaves falling from
// the trees. All one draw: a quad each, its shape made by the pixel shader. How they move and look: NatureLife.h.
//   natureFlowers, natureButterflies, natureDragonflies, naturePollen, natureLeaves 1 on
//   natureDensity how many of them (1), natureGlow how bright the blossoms are at night (1)
//   natureInfo status: /run print(GetCVar("natureInfo"))
namespace HD::Nature {

void RegisterCVars();
// Draws them onto the world if `pack` is the one in use: just before the fireflies, for the same reasons.
void World(Visuals::Mode pack);

}  // namespace HD::Nature

#endif
