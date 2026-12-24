#ifndef ENGINE_SOURCE_COMSAT_COMSATSOUNDGAIN_H
#define ENGINE_SOURCE_COMSAT_COMSATSOUNDGAIN_H

#include <cmath>

namespace ComSat {
namespace Sound {

// Esteria: volume above 100% bends loud peaks towards full scale instead of cutting them off flat.
inline float SoftLimit(float sample) {
    const float knee = 0.6f;
    float size = fabsf(sample);
    if (size <= knee) {
        return sample;
    }
    return copysignf(knee + (1.0f - knee) * tanhf((size - knee) / (1.0f - knee)), sample);
}

// The "voices you hear" setting (0..1) as a gain: half way is the voice as sent, full is four times that (+12 dB).
inline float PlaybackGain(float setting) {
    float value = setting < 0.0f ? 0.0f : (setting > 1.0f ? 1.0f : setting);
    return 4.0f * value * value;
}

}
}

#endif
