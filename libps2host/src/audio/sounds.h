#ifndef AUDIO_SOUNDS_H
#define AUDIO_SOUNDS_H

#include <memory>
#include <vector>

namespace Ps2Host {

// How many samples a voice hears at a time.
const int kHeardSamples = 4;

struct Recording {
    std::vector<short> samples; // the first kHeardSamples are silence
    int end = 0;                // the first place where a voice would hear too few samples
    int repeated = 0;           // how far the sound goes back from there, or 0 if it's over
};

struct Sound {
    std::shared_ptr<const Recording> recording; // shared with the voices that play it
};

} // namespace Ps2Host

#endif
