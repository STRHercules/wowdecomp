#ifndef WOW_SOURCE_WORLDCLIENT_STORMFRONTS_H
#define WOW_SOURCE_WORLDCLIENT_STORMFRONTS_H

#include <cstdint>
#include <vector>

#include "WoW/Source/WorldClient/Storms.h"

// Not in the original binary. Storms that roll over the world instead of a whole zone's weather switching at once: where
// they are is Storms.h, this makes the client's own weather (World::s_weather: rain, snow, dust, grey sky, wind, wet
// ground), its sounds, the flashes and the thunder of the ones overhead. Weather the server sends goes before them.
// With both visual packs; Stock keeps the original weather.
//   rollingStorms 1 on, stormAmount how many (1), stormFlash how bright the flashes (1), stormThunder how loud (1)
//   stormDistant 1 draws the far ones and the bolts (HD/HdStorm.cpp)
//   stormHail, stormHurricanes 1 with them
//   stormTest 1 drizzle, 2 rain, 3 thunderstorm, 4 hail, 5 blizzard, 6 hurricane: one comes over you now; 0 ends it
//   stormInfo status: /run print(GetCVar("stormInfo"))
namespace StormFronts {

struct Bolt {
    Storms::Strike strike;
    float light;        // 0..1 now
};

struct View {
    std::vector<Storms::Storm> storms;      // around the player, up to kSeen
    std::vector<Bolt> bolts;                // alight now
    Storms::Kind kind = Storms::Kind::None; // what falls here
    float yield = 0.0f;                     // 0..1 how much of a storm's worst reaches the ground here
    float ground = 0.0f;                    // the land's height under the player, eased
    double seconds = 0.0;                   // the server's clock
};
constexpr double kSeen = 7000.0;            // yards

// What there is where the player stands, for whatever else follows the weather. All 0 without the storms.
struct Weather {
    Storms::Kind kind = Storms::Kind::None;
    float fall = 0.0f;      // 0..1 how hard it rains, snows or blows dust
    float hail = 0.0f;      // 0..1
    float gale = 0.0f;      // 0..1
    float great = 0.0f;     // 0..1 how far inside a hurricane, its eye with it
};
const Weather& Here();

// The server's clock, unix seconds: what follows it is the same for every player.
double Clock();
// Whether a map has weather and open air at all.
bool OpenAir(int32_t map);

void RegisterCVars();
// Once a frame, before the world is animated and drawn (after LivingWind::Update).
void Update(float elapsedSec);
// The server's weather for the zone; false: it is clear and the storms have the sky, so it is not to be applied.
bool ServerWeather(uint32_t type, float intensity);
// The client's weather was cleared, as on the way to another map: the server sends its own again.
void WorldLeft();
// The server's clock, unix seconds, as it comes with a packet.
void ServerTime(uint32_t unixSeconds);
// The same in milliseconds (mod-seamless-ocean, every ten seconds): near enough for every player's waves to agree.
void ServerTimeMs(uint64_t unixMs);
// This frame's, for the renderer; null when there are none to draw.
const View* Current();

}  // namespace StormFronts

#endif
