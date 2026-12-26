// A graphics card for a test.
#ifndef TESTS_TEST_DEVICE_H
#define TESTS_TEST_DEVICE_H

#include <cstdio>
#include <cstdlib>

#include <SDL3/SDL.h>

// Ends the test as skipped if there's no graphics card that takes shaders like these, or as failed if
// PS2HOST_NEEDS_GRAPHICS_CARD is set, which is for computers that are known to have one.
inline SDL_GPUDevice* OpenTestDevice(SDL_GPUShaderFormat format) {
    SDL_SetHint(SDL_HINT_MAC_BACKGROUND_APP, "1");
    SDL_GPUDevice* device = SDL_Init(SDL_INIT_VIDEO) ? SDL_CreateGPUDevice(format, false, nullptr) : nullptr;
    if (!device) {
        std::printf("No graphics card: %s\n", SDL_GetError());
        std::exit(std::getenv("PS2HOST_NEEDS_GRAPHICS_CARD") ? 1 : 77);
    }
    return device;
}

#endif
