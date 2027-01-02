#pragma once

// Not in Lumenveil: the moving open sea of a liquid pass, for the water's slope and foam. Filled by HdWater.cpp;
// WoW/Source/WorldClient/HD/SeaSwell.h holds the sum itself.
namespace GxEffects { struct Texture; }

struct LumenveilSea {
    // player xy, size, 1 / fade width | wave phases, fade start | roller phase, its height, along phase, seconds |
    // wake map offset, 1 / its width in yards, 1 if there is one
    float swell[4][4];
    float hulls[48][4];   // the nearest eight ships, six rows each (HdWaterShaders.h)
    GxEffects::Texture* wake;
};
