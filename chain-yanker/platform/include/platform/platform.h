#pragma once

namespace Platform {

// Name of the operating system this build is for.
const char* Name();

struct Options {
    // Runs without a window or sound hardware, using SDL's dummy drivers.
    bool headless = false;
    // Logs gamepads as they come and go, and every change to a pad.
    bool logInput = false;
};

// Opens the window, input and audio. Returns false, after logging why, if there
// is no window. Missing audio is only a warning. Call Stop in either case.
bool Start(const Options& options);

// Handles waiting window and input events, then updates the pads. Returns false
// once the player has asked to quit.
bool Update();

void Stop();

} // namespace Platform
