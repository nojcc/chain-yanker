#pragma once

#include <SDL3/SDL.h>

namespace Input {

bool Start();
void HandleEvent(const SDL_Event& event);
void Update();
void Stop();

} // namespace Input
