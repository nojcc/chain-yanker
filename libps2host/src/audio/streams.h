#ifndef AUDIO_STREAMS_H
#define AUDIO_STREAMS_H

namespace Ps2Host {

// Adds the next kSoundBlockLength samples of every stream to a block.
void MixSoundStreams(short* samples);

} // namespace Ps2Host

#endif
