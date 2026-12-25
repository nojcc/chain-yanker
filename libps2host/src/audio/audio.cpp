#include "ps2host/audio.h"

#include <SDL3/SDL.h>

#include "audio/streams.h"

namespace Ps2Host {
namespace {

SDL_AudioStream* stream;
SDL_Mutex* sourceLock;
SoundSource source;
void* sourceArgument;

// SDL calls this on its audio thread whenever the output needs more sound.
void SDLCALL Fill(void*, SDL_AudioStream* output, int needed, int) {
    while (needed > 0) {
        short samples[kSoundBlockLength * 2] = {};
        SDL_LockMutex(sourceLock);
        if (source) {
            source(samples, sourceArgument);
        }
        SDL_UnlockMutex(sourceLock);
        MixSoundStreams(samples);
        if (!SDL_PutAudioStreamData(output, samples, sizeof(samples))) {
            return;
        }
        needed -= static_cast<int>(sizeof(samples));
    }
}

} // namespace

bool OpenSound() {
    sourceLock = sourceLock ? sourceLock : SDL_CreateMutex();
    const SDL_AudioSpec spec = {SDL_AUDIO_S16, 2, kSoundRate};
    if (SDL_InitSubSystem(SDL_INIT_AUDIO)) {
        stream = SDL_OpenAudioDeviceStream(SDL_AUDIO_DEVICE_DEFAULT_PLAYBACK, &spec, Fill, nullptr);
    }
    if (!stream || !SDL_ResumeAudioStreamDevice(stream)) {
        SDL_LogWarn(SDL_LOG_CATEGORY_AUDIO, "Sound is unavailable: %s", SDL_GetError());
        CloseSound();
        return false;
    }
    return true;
}

void CloseSound() {
    SDL_DestroyAudioStream(stream);
    stream = nullptr;
}

void SetSoundSource(SoundSource newSource, void* argument) {
    // Without the lock there's no sound yet, so nothing else uses these.
    SDL_LockMutex(sourceLock);
    source = newSource;
    sourceArgument = argument;
    SDL_UnlockMutex(sourceLock);
}

} // namespace Ps2Host
