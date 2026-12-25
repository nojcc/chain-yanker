#include "audio/mixer.h"

#include <algorithm>
#include <cmath>

#include "audio/streams.h"
#include "audio/voices.h"
#include "ps2host/audio.h"

namespace Ps2Host {

void MixSound(short* samples) {
    float sums[kSoundBlockLength * 2];
    std::copy_n(samples, kSoundBlockLength * 2, sums);
    AddSoundStreams(sums);
    AddVoices(sums);
    for (int i = 0; i < kSoundBlockLength * 2; i++) {
        samples[i] = static_cast<short>(std::lround(std::clamp(sums[i], -32768.0f, 32767.0f)));
    }
}

} // namespace Ps2Host
