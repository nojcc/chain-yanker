// SDL virtual gamepads, which stand in for real ones in the tests.
#ifndef TESTS_VIRTUAL_GAMEPAD_H
#define TESTS_VIRTUAL_GAMEPAD_H

#include <SDL3/SDL.h>

// Call before SDL starts. A real gamepad would take a port.
inline void IgnoreRealGamepads() {
    SDL_SetHint(SDL_HINT_JOYSTICK_HIDAPI, "0");
    SDL_SetHint(SDL_HINT_JOYSTICK_MFI, "0");
    SDL_SetHint(SDL_HINT_JOYSTICK_IOKIT, "0");
}

// What SDL last told a gamepad's motors, and how many times it did.
struct Rumble {
    int big;
    int small;
    int calls;
};

inline bool SDLCALL SetRumble(void* rumble, Uint16 big, Uint16 small) {
    Rumble* const motors = static_cast<Rumble*>(rumble);
    *motors = {big, small, motors->calls + 1};
    return true;
}

// Without a place for its rumble, the gamepad has no motors.
inline SDL_Joystick* AttachGamepad(Rumble* rumble = nullptr) {
    SDL_VirtualJoystickDesc desc;
    SDL_INIT_INTERFACE(&desc);
    desc.type = SDL_JOYSTICK_TYPE_GAMEPAD;
    desc.naxes = SDL_GAMEPAD_AXIS_COUNT;
    desc.nbuttons = SDL_GAMEPAD_BUTTON_COUNT;
    if (rumble != nullptr) {
        desc.userdata = rumble;
        desc.Rumble = SetRumble;
    }
    return SDL_OpenJoystick(SDL_AttachVirtualJoystick(&desc));
}

inline void Detach(SDL_Joystick* joystick) {
    SDL_DetachVirtualJoystick(SDL_GetJoystickID(joystick));
    SDL_CloseJoystick(joystick);
}

inline void ReleaseTriggers(SDL_Joystick* joystick) {
    SDL_SetJoystickVirtualAxis(joystick, SDL_GAMEPAD_AXIS_LEFT_TRIGGER, SDL_JOYSTICK_AXIS_MIN);
    SDL_SetJoystickVirtualAxis(joystick, SDL_GAMEPAD_AXIS_RIGHT_TRIGGER, SDL_JOYSTICK_AXIS_MIN);
}

#endif
