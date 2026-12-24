#pragma once

#include <SDL3/SDL.h>

namespace Input {

// With log set, logs gamepads as they come and go, and every change to a pad.
bool Start(bool log);
void HandleEvent(const SDL_Event& event);
void Update();
void Stop();

} // namespace Input
