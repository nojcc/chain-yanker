#ifndef AUDIO_MIXER_H
#define AUDIO_MIXER_H

namespace Ps2Host {

// Adds the next kSoundBlockLength samples of every stream and voice to a block. What is too loud is cut off.
void MixSound(short* samples);

} // namespace Ps2Host

#endif
