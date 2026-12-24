// What the window tells the input.
#pragma once

#include <SDL3/SDL.h>

namespace Ps2Host {

void HandleInputEvent(const SDL_Event& event);
void UpdateInput();

} // namespace Ps2Host
