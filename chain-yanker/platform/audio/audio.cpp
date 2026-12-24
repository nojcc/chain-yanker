#include "audio/audio.h"

#include <SDL3/SDL.h>

static SDL_AudioStream* sStream;

// SDL calls this on its audio thread whenever the output needs more sound.
static void SDLCALL FillWithSilence(void*, SDL_AudioStream* stream, int needed, int) {
    static const Uint8 silence[4096] = {};
    while (needed > 0) {
        const int size = SDL_min(needed, static_cast<int>(sizeof(silence)));
        if (!SDL_PutAudioStreamData(stream, silence, size)) {
            return;
        }
        needed -= size;
    }
}

bool Audio::Start() {
    if (!SDL_InitSubSystem(SDL_INIT_AUDIO)) {
        return false;
    }
    // The PS2's sound processor outputs 16-bit stereo at 48 kHz.
    const SDL_AudioSpec spec = {SDL_AUDIO_S16, 2, 48000};
    sStream = SDL_OpenAudioDeviceStream(SDL_AUDIO_DEVICE_DEFAULT_PLAYBACK, &spec, FillWithSilence, nullptr);
    return sStream != nullptr && SDL_ResumeAudioStreamDevice(sStream);
}

void Audio::Stop() {
    SDL_DestroyAudioStream(sStream);
    sStream = nullptr;
}
