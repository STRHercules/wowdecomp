#pragma once

// Not in Lumenveil: the moving open sea of a liquid pass, for the water's slope and foam. Filled by HdWater.cpp;
// WoW/Source/WorldClient/HD/SeaSwell.h holds the sum itself.
namespace GxEffects { struct Texture; }

struct LumenveilSea {
    // player xy, 1 if the sea moves, 1 / fade width | wave phases, fade start | roller phase, its height, along phase,
    // seconds | wake map offset, 1 / its width in yards, 1 if there is one | the strength grid's first node, 1 / spacing
    float swell[5][4];
    float nodes[21][4];   // the sea's strength at the 9 x 9 nodes of that grid, one after the other
    float hulls[48][4];   // the nearest eight ships, six rows each (HdWaterShaders.h)
    GxEffects::Texture* wake;
};
