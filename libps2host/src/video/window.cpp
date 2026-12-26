#include "ps2host/video.h"

#include <memory>
#include <mutex>
#include <utility>
#include <vector>

#include <SDL3/SDL.h>

#include "drawing/graphics_card.h"
#include "drawing/renderer.h"
#include "input/input.h"
#include "video/window.h"

namespace Ps2Host {
namespace {

constexpr int kWindowHeight = 720; // the width comes from the shape

VideoSettings settings;
bool isHeadless;
bool isHiding; // headless, with a window that isn't shown, because a graphics card needs one

SDL_Window* window;
SDL_Renderer* renderer;
SDL_Texture* texture;
SDL_GPUDevice* device;                        // null unless a graphics card draws
std::shared_ptr<SDL_GPUTexture> shownPicture; // the one that the texture is, if it's on the card

// The image that ShowImage was last given, until the window takes it.
std::mutex imageLock;
std::vector<unsigned char> image;
std::shared_ptr<SDL_GPUTexture> picture; // instead of the image, if it's on the card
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
    if (picture && picture == shownPicture) {
        return;
    }
    SDL_DestroyTexture(texture);
    texture = nullptr;
    shownPicture = picture;
    if (picture) {
        const SDL_PropertiesID properties = SDL_CreateProperties();
        SDL_SetPointerProperty(properties, SDL_PROP_TEXTURE_CREATE_GPU_TEXTURE_POINTER, picture.get());
        SDL_SetNumberProperty(properties, SDL_PROP_TEXTURE_CREATE_FORMAT_NUMBER, SDL_PIXELFORMAT_RGBA32);
        SDL_SetNumberProperty(properties, SDL_PROP_TEXTURE_CREATE_WIDTH_NUMBER, imageWidth);
        SDL_SetNumberProperty(properties, SDL_PROP_TEXTURE_CREATE_HEIGHT_NUMBER, imageHeight);
        texture = SDL_CreateTextureWithProperties(renderer, properties);
        SDL_DestroyProperties(properties);
        if (!texture) {
            LogFailure("Can't show a picture");
        }
        return;
    }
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
    const float imageWide = static_cast<float>(isTextureScreen ? settings.aspectWidth : texture->w);
    const float imageHigh = static_cast<float>(isTextureScreen ? settings.aspectHeight : texture->h);
    const float fit = SDL_min(static_cast<float>(width) / imageWide, static_cast<float>(height) / imageHigh);
    const float scale = fit >= 1 && !isTextureScreen ? SDL_floorf(fit) : fit;
    SDL_FRect place = {};
    place.w = imageWide * scale;
    place.h = imageHigh * scale;
    place.x = SDL_floorf((static_cast<float>(width) - place.w) / 2);
    place.y = SDL_floorf((static_cast<float>(height) - place.h) / 2);
    SDL_RenderTexture(renderer, texture, nullptr, &place);
}

// Lets a graphics card draw, both the pictures of ps2host/drawing.h and the window. Returns false, after logging why,
// if that fails.
bool UseGraphicsCard(const Rendering::View& view) {
    device = SDL_CreateGPUDevice(Rendering::kShaderFormat, false, nullptr);
    if (!device) {
        return LogFailure("No graphics card can draw this");
    }
    std::unique_ptr<Rendering::Renderer> card = Rendering::MakeGraphicsCardRenderer(device, view);
    renderer = card ? SDL_CreateGPURenderer(device, window) : nullptr;
    if (!renderer) {
        LogFailure("Can't draw with the graphics card");
        card.reset();
        SDL_DestroyGPUDevice(device);
        device = nullptr;
        return false;
    }
    Rendering::SetRenderer(std::move(card));
    return true;
}

} // namespace

bool SetVideo(const VideoSettings& newSettings) {
    const int width = newSettings.aspectWidth, height = newSettings.aspectHeight;
    if (newSettings.resolution < 1 || newSettings.resolution > 4 || width < 1 || width > 1000 || height < 1 ||
        width * 3 < height * 4 || width > height * 4) {
        return false;
    }
    settings = newSettings;
    return true;
}

void RunHeadless(bool usesGraphicsCard) {
    isHeadless = true;
    isHiding = usesGraphicsCard;
    if (isHiding) {
        SDL_SetHint(SDL_HINT_MAC_BACKGROUND_APP, "1");
    } else {
        SDL_SetHint(SDL_HINT_VIDEO_DRIVER, "dummy");
        SDL_SetHint(SDL_HINT_RENDER_DRIVER, SDL_SOFTWARE_RENDERER);
    }
    SDL_SetHint(SDL_HINT_AUDIO_DRIVER, "dummy");
}

bool OpenWindow(const char* title) {
    if (!SDL_InitSubSystem(SDL_INIT_VIDEO)) {
        return LogFailure("Can't start video");
    }
    window =
        SDL_CreateWindow(title, kWindowHeight * settings.aspectWidth / settings.aspectHeight, kWindowHeight,
                         SDL_WINDOW_RESIZABLE | SDL_WINDOW_HIGH_PIXEL_DENSITY | (isHiding ? SDL_WINDOW_HIDDEN : 0));
    if (!window) {
        return LogFailure("Can't open a window");
    }
    const Rendering::View view = {settings.resolution, settings.aspectWidth, settings.aspectHeight};
    if (!settings.usesGraphicsCard || (isHeadless && !isHiding) || !UseGraphicsCard(view)) {
        Rendering::SetRenderer(Rendering::MakeProcessorRenderer(view));
        renderer = SDL_CreateRenderer(window, nullptr);
    }
    if (!renderer) {
        return LogFailure("Can't draw in the window");
    }
    // Otherwise the display can change pictures halfway down.
    if (!isHeadless && !SDL_SetRenderVSync(renderer, 1)) {
        LogFailure("Can't wait for the display");
    }
    isDrawingNeeded = true;
    return true;
}

void CloseWindow() {
    Rendering::SetRenderer(nullptr);
    ShowImage(nullptr, 0, 0);
    SDL_DestroyTexture(texture);
    shownPicture = nullptr;
    SDL_DestroyRenderer(renderer);
    SDL_DestroyWindow(window);
    SDL_DestroyGPUDevice(device);
    device = nullptr;
    texture = nullptr;
    renderer = nullptr;
    window = nullptr;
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
    picture = nullptr;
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

bool ShowTexture(SDL_GPUDevice* from, const std::shared_ptr<SDL_GPUTexture>& newPicture, int width, int height) {
    if (from != device) {
        return false;
    }
    std::lock_guard lock(imageLock);
    image.clear();
    picture = newPicture;
    imageWidth = width;
    imageHeight = height;
    isImageScreen = isImageNew = true;
    return true;
}

} // namespace Ps2Host
