#ifndef WOW_SOURCE_WORLDCLIENT_HD_HDFIREFLIES_H
#define WOW_SOURCE_WORLDCLIENT_HD_HDFIREFLIES_H

#include "WoW/Source/Ui/Visuals.h"

// Not in the original binary. Fireflies over grass and undergrowth at night, for both visual packs. Each is a small light:
// one draw puts a quad over every visible firefly's reach, and its pixels take the glow in the air and the light on
// the surface behind them from the world's depth, so the cost follows the pixels lit, not lights x screen.
//   fireflies 1 on, firefliesDensity how many (1), firefliesBrightness glow and light (1),
//   firefliesInfo status: /run print(GetCVar("firefliesInfo"))
namespace HD::Fireflies {

void RegisterCVars();
// Draws them onto the world if `pack` is the one in use: Azeroth Remastered before its bloom, Lumenveil after its fog
// (earlier, its spell lights would take them for spells).
void World(Visuals::Mode pack);

}  // namespace HD::Fireflies

#endif
