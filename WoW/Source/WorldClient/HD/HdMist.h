#ifndef WOW_SOURCE_WORLDCLIENT_HD_HDMIST_H
#define WOW_SOURCE_WORLDCLIENT_HD_HDMIST_H

#include "WoW/Source/Ui/Visuals.h"

// Not in the original binary. Mist on the land for both visual packs: in the hollows and over water in the morning, in
// banks that roll in with the wind at night, and the thick air of blizzards, sandstorms and hurricanes. When and where is
// GroundMist.h. One full-screen pass, Vulkan only, and none when there is nothing to see.
//   morningMist, rollingFog 1 on, mistAmount how thick (1)
//   mistTest 1 morning mist here and now, 2 a bank of fog rolls over you, 0 ends it
//   mistInfo status: /run print(GetCVar("mistInfo"))
namespace HD::Mist {

void RegisterCVars();
// Draws it onto the world if `pack` is the one in use: after the far storms, before the blossoms.
void World(Visuals::Mode pack);

}  // namespace HD::Mist

#endif
