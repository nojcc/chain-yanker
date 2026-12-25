// What CRI's players for music and for movies share.
#ifndef CRI_INTERNAL_H
#define CRI_INTERNAL_H

#include <algorithm>
#include <cmath>

#include "ps2host/audio.h"

// Sets the volume of a stream in tenths of a decibel: 0 is as loud as the file, and less is
// quieter. A stream with two channels plays one on each side.
inline void SetStreamVolume(Ps2Host::SoundStream* stream, int channels, int volume) {
    const float factor = std::pow(10.0f, static_cast<float>(std::min(volume, 0)) / 200);
    Ps2Host::SetSoundStreamVolume(stream, 0, factor, channels == 1 ? factor : 0);
    if (channels == 2) {
        Ps2Host::SetSoundStreamVolume(stream, 1, 0, factor);
    }
}

#endif
