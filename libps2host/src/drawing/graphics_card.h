// Draws with a graphics card, through SDL.
#ifndef PS2HOST_DRAWING_GRAPHICS_CARD_H
#define PS2HOST_DRAWING_GRAPHICS_CARD_H

#include <memory>

#include <SDL3/SDL_gpu.h>

#include "drawing/renderer.h"

namespace Ps2Host::Rendering {

// The shaders are only written for Metal.
constexpr SDL_GPUShaderFormat kShaderFormat = SDL_GPU_SHADERFORMAT_MSL;

// Returns null, after logging why, if the graphics card can't do it. The device has to outlive the renderer.
std::unique_ptr<Renderer> MakeGraphicsCardRenderer(SDL_GPUDevice* device, const View& view);

} // namespace Ps2Host::Rendering

#endif
