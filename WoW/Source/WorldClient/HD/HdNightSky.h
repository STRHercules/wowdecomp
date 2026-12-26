#ifndef WOW_SOURCE_WORLDCLIENT_HD_HDNIGHTSKY_H
#define WOW_SOURCE_WORLDCLIENT_HD_HDNIGHTSKY_H

class CRect;

// Not in the original binary. The night sky of both visual packs in place of the stock star model: some 7500 stars of
// their own brightness and colour that turn with the hours and the seasons, constellations, the Milky Way and nebulae,
// shooting stars and now and then a comet (NightSky.h). Vulkan only; zones with a skybox of their own keep it.
//   nightSky 1 on, 0 the stock stars; nightSkyStars / nightSkyNebula brightness; nightSkyMeteors how many;
//   nightSkyLines 1 joins the constellations' stars; nightSkyComet 0 never, 1 when one is due, 2 always;
//   nightSkyInfo status: /run print(GetCVar("nightSkyInfo"))
namespace HD::NightSkyLayer {

void RegisterCVars();
// From DayNight::RenderSky, before the moon and the dome's colours are drawn over it. False: draw the stock stars.
bool Render(const CRect& rect);

}  // namespace HD::NightSkyLayer

#endif
