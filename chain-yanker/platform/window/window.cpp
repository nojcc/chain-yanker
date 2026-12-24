#include "window/window.h"

#include <SDL3/SDL.h>

static SDL_Window* sWindow;

bool Window::Open(const char* title, int width, int height) {
    if (!SDL_InitSubSystem(SDL_INIT_VIDEO)) {
        SDL_LogError(SDL_LOG_CATEGORY_VIDEO, "Can't start video: %s", SDL_GetError());
        return false;
    }
    sWindow = SDL_CreateWindow(title, width, height, SDL_WINDOW_RESIZABLE | SDL_WINDOW_HIGH_PIXEL_DENSITY);
    if (sWindow == nullptr) {
        SDL_LogError(SDL_LOG_CATEGORY_VIDEO, "Can't open a window: %s", SDL_GetError());
        return false;
    }
    return true;
}

void Window::Close() {
    SDL_DestroyWindow(sWindow);
    sWindow = nullptr;
}
