// What the graphics chip needs from the window.
#ifndef PS2HOST_VIDEO_WINDOW_H
#define PS2HOST_VIDEO_WINDOW_H

#include <memory>

#include <SDL3/SDL_gpu.h>

namespace Ps2Host {

// Any thread may call this. It's ShowScreen for a picture that is on a graphics card, which isn't copied. Returns false
// if the window doesn't use this device.
bool ShowTexture(SDL_GPUDevice* device, const std::shared_ptr<SDL_GPUTexture>& texture, int width, int height);

} // namespace Ps2Host

#endif
