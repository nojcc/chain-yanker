// Sound output in the form the PS2's sound processor makes it: 16-bit stereo, 48000 samples a second.
#ifndef CHAINYANKER_AUDIO_H
#define CHAINYANKER_AUDIO_H

namespace ChainYanker {

const int kSoundRate = 48000;

// How many samples a source makes at a time.
const int kSoundBlockLength = 256;

// Fills one block: a left and a right sample, kSoundBlockLength times.
typedef void (*SoundSource)(short* samples, void* argument);

// Starts the sound, which is silent until there is a source. Returns false, after logging why, if there's no device to
// play it on.
bool OpenSound();
void CloseSound();

// Sets what makes the sound, or null for silence. The source is called on a thread of its own whenever the device needs
// another block, so it may not wait. Once this returns, the source before it is no longer in use. A source may not call
// this itself.
void SetSoundSource(SoundSource source, void* argument);

} // namespace ChainYanker

#endif
