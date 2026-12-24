#include "platform/platform.h"

#include <SDL3/SDL.h>

#include "audio/audio.h"
#include "input/input.h"
#include "window/window.h"

bool Platform::Start(const Options& options) {
    if (options.headless) {
        SDL_SetHint(SDL_HINT_VIDEO_DRIVER, "dummy");
        SDL_SetHint(SDL_HINT_AUDIO_DRIVER, "dummy");
    }
    if (!Window::Open("Chain Yanker", 960, 720)) {
        return false;
    }
    if (!Input::Start(options.logInput)) {
        SDL_LogWarn(SDL_LOG_CATEGORY_INPUT, "Gamepads are unavailable: %s", SDL_GetError());
    }
    if (!Audio::Start()) {
        SDL_LogWarn(SDL_LOG_CATEGORY_AUDIO, "Audio is unavailable: %s", SDL_GetError());
    }
    return true;
}

bool Platform::Update() {
    bool running = true;
    SDL_Event event;
    while (SDL_PollEvent(&event)) {
        if (event.type == SDL_EVENT_QUIT) {
            running = false;
        }
        Input::HandleEvent(event);
    }
    Input::Update();
    return running;
}

void Platform::Stop() {
    Audio::Stop();
    Input::Stop();
    Window::Close();
    SDL_Quit();
}
