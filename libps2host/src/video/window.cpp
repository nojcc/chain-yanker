#include "ps2host/video.h"

#include <mutex>
#include <vector>

#include <SDL3/SDL.h>

#include "input/input.h"

namespace Ps2Host {
namespace {

// Three quarters as high as it's wide, like a television.
constexpr int kWindowWidth = 960;
constexpr int kWindowHeight = 720;

SDL_Window* window;
SDL_Renderer* renderer;
SDL_Texture* texture;

// The image that ShowImage was last given, until the window takes it.
std::mutex imageLock;
std::vector<unsigned char> image;
int imageWidth;
int imageHeight;
bool isImageScreen;
bool isImageNew;

bool isTextureScreen;

bool isDrawingNeeded;

bool LogFailure(const char* what) {
    SDL_LogError(SDL_LOG_CATEGORY_VIDEO, "%s: %s", what, SDL_GetError());
    return false;
}

void TakeImage() {
    std::lock_guard lock(imageLock);
    if (!isImageNew) {
        return;
    }
    isImageNew = false;
    isTextureScreen = isImageScreen;
    isDrawingNeeded = true;
    SDL_DestroyTexture(texture);
    texture = nullptr;
    if (image.empty()) {
        return;
    }
    texture = SDL_CreateTexture(renderer, SDL_PIXELFORMAT_RGBA32, SDL_TEXTUREACCESS_STATIC, imageWidth, imageHeight);
    if (!texture || !SDL_UpdateTexture(texture, nullptr, image.data(), imageWidth * 4) ||
        !SDL_SetTextureScaleMode(texture, isTextureScreen ? SDL_SCALEMODE_LINEAR : SDL_SCALEMODE_NEAREST) ||
        !SDL_SetTextureBlendMode(texture, SDL_BLENDMODE_BLEND)) {
        LogFailure("Can't show an image");
    }
}

void Draw() {
    SDL_SetRenderDrawColor(renderer, 0, 0, 0, SDL_ALPHA_OPAQUE);
    SDL_RenderClear(renderer);
    int width, height;
    if (!texture || !SDL_GetCurrentRenderOutputSize(renderer, &width, &height)) {
        return;
    }
    const float imageWide = static_cast<float>(isTextureScreen ? 4 : texture->w);
    const float imageHigh = static_cast<float>(isTextureScreen ? 3 : texture->h);
    const float fit = SDL_min(static_cast<float>(width) / imageWide, static_cast<float>(height) / imageHigh);
    const float scale = fit >= 1 && !isTextureScreen ? SDL_floorf(fit) : fit;
    SDL_FRect place = {};
    place.w = imageWide * scale;
    place.h = imageHigh * scale;
    place.x = SDL_floorf((static_cast<float>(width) - place.w) / 2);
    place.y = SDL_floorf((static_cast<float>(height) - place.h) / 2);
    SDL_RenderTexture(renderer, texture, nullptr, &place);
}

} // namespace

void RunHeadless() {
    SDL_SetHint(SDL_HINT_VIDEO_DRIVER, "dummy");
    SDL_SetHint(SDL_HINT_RENDER_DRIVER, SDL_SOFTWARE_RENDERER);
    SDL_SetHint(SDL_HINT_AUDIO_DRIVER, "dummy");
}

bool OpenWindow(const char* title) {
    if (!SDL_InitSubSystem(SDL_INIT_VIDEO)) {
        return LogFailure("Can't start video");
    }
    window = SDL_CreateWindow(title, kWindowWidth, kWindowHeight, SDL_WINDOW_RESIZABLE | SDL_WINDOW_HIGH_PIXEL_DENSITY);
    if (!window) {
        return LogFailure("Can't open a window");
    }
    renderer = SDL_CreateRenderer(window, nullptr);
    if (!renderer) {
        return LogFailure("Can't draw in the window");
    }
    isDrawingNeeded = true;
    return true;
}

void CloseWindow() {
    SDL_DestroyTexture(texture);
    SDL_DestroyRenderer(renderer);
    SDL_DestroyWindow(window);
    texture = nullptr;
    renderer = nullptr;
    window = nullptr;
    ShowImage(nullptr, 0, 0);
    SDL_Quit();
}

bool UpdateWindow() {
    bool isRunning = true;
    SDL_Event event;
    while (SDL_PollEvent(&event)) {
        if (event.type == SDL_EVENT_QUIT) {
            isRunning = false;
        } else if (event.type == SDL_EVENT_WINDOW_EXPOSED || event.type == SDL_EVENT_WINDOW_PIXEL_SIZE_CHANGED) {
            isDrawingNeeded = true;
        } else {
            HandleInputEvent(event);
        }
    }
    UpdateInput();
    if (renderer) {
        TakeImage();
        if (isDrawingNeeded) {
            isDrawingNeeded = false;
            Draw();
            SDL_RenderPresent(renderer);
        }
    }
    return isRunning;
}

bool SaveWindowImage(const char* path) {
    if (!renderer) {
        SDL_SetError("There is no window");
        return LogFailure("Can't save an image of the window");
    }
    // What was presented can't be read back, so this draws it again.
    TakeImage();
    Draw();
    SDL_Surface* surface = SDL_RenderReadPixels(renderer, nullptr);
    const bool isSaved = surface && SDL_SavePNG(surface, path);
    SDL_DestroySurface(surface);
    return isSaved || LogFailure("Can't save an image of the window");
}

static void Show(const unsigned char* pixels, int width, int height, bool isScreen) {
    std::lock_guard lock(imageLock);
    image.clear();
    if (pixels && width > 0 && height > 0) {
        image.assign(pixels, pixels + static_cast<size_t>(width) * static_cast<size_t>(height) * 4);
    }
    imageWidth = width;
    imageHeight = height;
    isImageScreen = isScreen;
    isImageNew = true;
}

void ShowImage(const unsigned char* pixels, int width, int height) {
    Show(pixels, width, height, false);
}

void ShowScreen(const unsigned char* pixels, int width, int height) {
    Show(pixels, width, height, true);
}

} // namespace Ps2Host
