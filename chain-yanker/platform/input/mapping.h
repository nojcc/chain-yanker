#pragma once

#include <string>

#include <SDL3/SDL.h>

#include "platform/pad.h"

namespace Input {

// A pad with nothing held and both sticks centred.
PadState EmptyPad();

// Reads SDL_GetKeyboardState's array, which SDL_Scancode indexes.
PadState FromKeyboard(const bool* keys);

PadState FromGamepad(SDL_Gamepad* gamepad);

// Combines two devices that drive the same pad. The second one's sticks are used
// only where the first one's are centred.
PadState Merge(const PadState& first, const PadState& second);

// What's held, with pressures and stick positions, such as
// "cross 255, left stick 0 128". Sticks are left out while centred.
std::string Describe(const PadState& pad);

} // namespace Input
