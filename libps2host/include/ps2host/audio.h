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

// A sound for voices to play: samples in one channel, which end or go back to an earlier one.
struct Sound;

// Decodes a sound in the console's compressed format: a row of 16-byte blocks with 28 samples each. It ends or repeats
// where a block says so, and ends where the data does. Returns null if there isn't a whole block.
Sound* DecodeSound(const void* data, int size);

// Frees a sound. A voice that is playing it goes on.
void FreeSound(Sound* sound);

// How a voice's level moves. A level of 1 is the loudest.
struct Slope {
    double speed; // how much the level changes in a second. The voice gets quieter if this is negative
    // Whether it slows down: on the way up to a quarter of the speed above a level of 3/4, and on the way down along
    // with the level.
    bool isCurved;
};

// How loud a voice is while it plays. The level starts at 0, goes up to 1 and then down to the sustain level. From
// there it moves as the sustain slope says until the voice is stopped, and then it goes down to 0.
struct Envelope {
    Slope attack, decay;
    double sustainLevel;
    Slope sustain, release;
};

// Works out an envelope from the two 16-bit words that describe one in the console's formats.
Envelope ReadEnvelope(int attackDecaySustain, int sustainRelease);

// The voices, of which there are as many as on the console. Each plays one sound at any rate and with an envelope. They
// play together with the streams and the source, and any thread but the source's can call these.
const int kVoiceCount = 48;

// Starts a sound from its beginning, whatever the voice played before.
void StartVoice(int voice, const Sound* sound);

// Lets a sound die away as its envelope says. Until then the voice is still playing.
void StopVoice(int voice);

// Whether a voice was started and its sound hasn't ended. Without an open device, no sound ends.
bool IsVoicePlaying(int voice);

// Sets how many of its sound's samples a voice plays in a second. The most is 4 times kSoundRate.
void SetVoiceRate(int voice, double rate);

void SetVoiceEnvelope(int voice, const Envelope& envelope);

// Sets how loud a voice is on each side, from -1 to 1. A negative volume turns the sound upside down.
void SetVoiceVolume(int voice, float left, float right);

} // namespace Ps2Host

#endif
