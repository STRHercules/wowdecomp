// SPDX-License-Identifier: GPL-3.0-or-later
#ifndef WOW_SOURCE_WORLDCLIENT_HD_HDFOREVERWAVES_H
#define WOW_SOURCE_WORLDCLIENT_HD_HDFOREVERWAVES_H

// Not in the original binary. WoW Forever's own wave compute on the graphics card (hdForeverWaves 1): 256 x 256 per
// FFT tile, up to 4 tiles of one water type. The order of the passes and their constants follow Madominator1's
// reconstruction (fe_eau_fin.h, suite_vagues.h). The shaders are read at run time from forever_data\waves\*.spv
// (built by make_forever_waves.py; they hold Forever code and are not part of the source). Without them, or if any
// step fails, the caller keeps the CPU waves of HdWaterWaves.

#include <cstdint>

#include "Engine/Source/Gx/GxEffects.h"

namespace HD {
    // One FFTTile row, its ten values in db2 order.
    struct ForeverWaveTile {
        float size;          // tile side, yards
        float values[9];     // amplitude, direction exponent, wind scale, then six foam values (not used here)
    };

    bool ForeverWavesEnabled();   // the hdForeverWaves cvar

    // Steps these tiles to now and fills their textures. heading in radians, scale = hdWaterWaveScale. The ocean has
    // textures of its own and a stronger wind; both follow the world wind (LivingWind) where the player stands.
    bool ForeverWavesUpdate(GxEffects::Device* device, const ForeverWaveTile* tiles, int32_t count, float heading, float scale, bool ocean);

    // Of the last ForeverWavesUpdate. r, g = dh/dx, dh/dy, b = height (yards), a = Jacobian, mipped: the layout the water shader reads.
    GxEffects::Texture* ForeverWavesTexture(int32_t cascade);

    void ForeverWavesRelease();

    // One line in Logs\forever_waves.log (at most 400 per run): which waves are drawn and why, for testing.
    void ForeverWavesLog(const char* format, ...);
}

#endif
