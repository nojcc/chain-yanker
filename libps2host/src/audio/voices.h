#ifndef AUDIO_VOICES_H
#define AUDIO_VOICES_H

namespace Ps2Host {

// Adds the next kSoundBlockLength samples of every voice to a block.
void AddVoices(float* sums);

} // namespace Ps2Host

#endif
