// Sound output in the form the PS2's sound processor makes it: 16-bit stereo, 48000 samples a second.
#ifndef PS2HOST_AUDIO_H
#define PS2HOST_AUDIO_H

namespace Ps2Host {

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

// A stream plays samples that a program writes ahead of time, for example from a file. All streams and the source play
// together, and what is too loud for 16 bits is cut off. Any thread but the source's can call these.
struct SoundStream;

// Makes a stream with 1 or 2 channels that holds up to this many samples a channel. It plays kSoundRate of them a
// second. Returns null if the arguments are out of range. One channel plays on both sides, two on one side each.
SoundStream* OpenSoundStream(int channels, int length);

// Stops a stream at once and frees it.
void CloseSoundStream(SoundStream* stream);

// Adds samples, a value for each channel at a time. Returns how many fit. When a stream runs out, it's silent until
// there are more.
int WriteSoundStream(SoundStream* stream, const short* samples, int count);

// How many samples wait to be played. Without an open device, that never goes down.
int GetSoundStreamLength(SoundStream* stream);

// Removes the samples that wait.
void ClearSoundStream(SoundStream* stream);

// A paused stream is silent and keeps its samples.
void PauseSoundStream(SoundStream* stream, bool isPaused);

// Sets how loud a channel is on each side, from 0 to 1.
void SetSoundStreamVolume(SoundStream* stream, int channel, float left, float right);

// The sound processor's voices. Each plays one sound from its memory, in its own compressed format, at any pitch and
// with an envelope. They play together with the streams and the source, and any thread but the source's can call these.
const int kVoiceCount = 48;
const int kSoundMemorySize = 0x200000;

// Copies compressed samples to the sound processor's memory. Returns false if they don't fit there.
bool WriteSoundMemory(int address, const void* data, int size);

// Starts a sound from its beginning, whatever the voice played before. A sound is a row of 16-byte blocks. It ends or
// repeats where a block says so.
void StartVoice(int voice, int address);

// Lets a sound die away as its envelope says. Until then the voice is still playing.
void StopVoice(int voice);

// Whether a voice was started and its sound hasn't ended. Without an open device, no sound ends.
bool IsVoicePlaying(int voice);

// Sets how fast a voice plays its samples: 0x1000 is kSoundRate a second, and 0x3FFF is the most.
void SetVoicePitch(int voice, int pitch);

// Sets the envelope from the two registers that describe it on the console, ADSR1 and ADSR2.
void SetVoiceEnvelope(int voice, int attackDecaySustain, int sustainRelease);

// Sets how loud a voice is on each side, from -0x4000 to 0x3FFF. A negative volume turns the sound upside down.
void SetVoiceVolume(int voice, int left, int right);

} // namespace Ps2Host

#endif
