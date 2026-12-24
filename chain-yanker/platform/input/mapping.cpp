#include "input/mapping.h"

namespace {

struct ButtonMapping {
    uint16_t button;
    int pressure; // -1 if the DualShock 2 doesn't measure this button's pressure
    SDL_Scancode key;
    SDL_GamepadButton gamepad;
};

// L2 and R2 are axes on SDL gamepads, so FromGamepad handles them separately.
constexpr ButtonMapping kButtons[] = {
    {PAD_SELECT, -1, SDL_SCANCODE_BACKSPACE, SDL_GAMEPAD_BUTTON_BACK},
    {PAD_START, -1, SDL_SCANCODE_RETURN, SDL_GAMEPAD_BUTTON_START},
    {PAD_L3, -1, SDL_SCANCODE_2, SDL_GAMEPAD_BUTTON_LEFT_STICK},
    {PAD_R3, -1, SDL_SCANCODE_4, SDL_GAMEPAD_BUTTON_RIGHT_STICK},
    {PAD_UP, PAD_PRESSURE_UP, SDL_SCANCODE_UP, SDL_GAMEPAD_BUTTON_DPAD_UP},
    {PAD_RIGHT, PAD_PRESSURE_RIGHT, SDL_SCANCODE_RIGHT, SDL_GAMEPAD_BUTTON_DPAD_RIGHT},
    {PAD_DOWN, PAD_PRESSURE_DOWN, SDL_SCANCODE_DOWN, SDL_GAMEPAD_BUTTON_DPAD_DOWN},
    {PAD_LEFT, PAD_PRESSURE_LEFT, SDL_SCANCODE_LEFT, SDL_GAMEPAD_BUTTON_DPAD_LEFT},
    {PAD_L1, PAD_PRESSURE_L1, SDL_SCANCODE_Q, SDL_GAMEPAD_BUTTON_LEFT_SHOULDER},
    {PAD_R1, PAD_PRESSURE_R1, SDL_SCANCODE_E, SDL_GAMEPAD_BUTTON_RIGHT_SHOULDER},
    {PAD_L2, PAD_PRESSURE_L2, SDL_SCANCODE_1, SDL_GAMEPAD_BUTTON_INVALID},
    {PAD_R2, PAD_PRESSURE_R2, SDL_SCANCODE_3, SDL_GAMEPAD_BUTTON_INVALID},
    {PAD_TRIANGLE, PAD_PRESSURE_TRIANGLE, SDL_SCANCODE_I, SDL_GAMEPAD_BUTTON_NORTH},
    {PAD_CIRCLE, PAD_PRESSURE_CIRCLE, SDL_SCANCODE_L, SDL_GAMEPAD_BUTTON_EAST},
    {PAD_CROSS, PAD_PRESSURE_CROSS, SDL_SCANCODE_K, SDL_GAMEPAD_BUTTON_SOUTH},
    {PAD_SQUARE, PAD_PRESSURE_SQUARE, SDL_SCANCODE_J, SDL_GAMEPAD_BUTTON_WEST},
};

// A trigger counts as held from this pressure on, so one that doesn't return
// exactly to zero isn't held forever.
constexpr uint8_t kTriggerThreshold = 0x20;

void Hold(PadState& pad, uint16_t button, int pressure, uint8_t amount) {
    pad.buttons |= button;
    if (pressure >= 0) {
        pad.pressure[pressure] = amount;
    }
}

uint8_t StickFromKeys(bool negative, bool positive) {
    if (negative == positive) {
        return PAD_STICK_CENTER;
    }
    return negative ? 0 : 0xFF;
}

uint8_t StickFromAxis(Sint16 value) {
    return static_cast<uint8_t>((value + 0x8000) >> 8);
}

void HoldTrigger(PadState& pad, uint16_t button, int pressure, Sint16 value) {
    const uint8_t amount = static_cast<uint8_t>(SDL_max(value, 0) >> 7);
    if (amount >= kTriggerThreshold) {
        Hold(pad, button, pressure, amount);
    }
}

uint8_t MergeStick(uint8_t first, uint8_t second) {
    return first != PAD_STICK_CENTER ? first : second;
}

} // namespace

PadState Input::EmptyPad() {
    PadState pad = {};
    pad.right_x = pad.right_y = pad.left_x = pad.left_y = PAD_STICK_CENTER;
    return pad;
}

PadState Input::FromKeyboard(const bool* keys) {
    PadState pad = EmptyPad();
    for (const ButtonMapping& mapping : kButtons) {
        if (keys[mapping.key]) {
            Hold(pad, mapping.button, mapping.pressure, 0xFF);
        }
    }
    pad.left_x = StickFromKeys(keys[SDL_SCANCODE_A], keys[SDL_SCANCODE_D]);
    pad.left_y = StickFromKeys(keys[SDL_SCANCODE_W], keys[SDL_SCANCODE_S]);
    pad.right_x = StickFromKeys(keys[SDL_SCANCODE_F], keys[SDL_SCANCODE_H]);
    pad.right_y = StickFromKeys(keys[SDL_SCANCODE_T], keys[SDL_SCANCODE_G]);
    return pad;
}

PadState Input::FromGamepad(SDL_Gamepad* gamepad) {
    PadState pad = EmptyPad();
    for (const ButtonMapping& mapping : kButtons) {
        if (mapping.gamepad != SDL_GAMEPAD_BUTTON_INVALID && SDL_GetGamepadButton(gamepad, mapping.gamepad)) {
            Hold(pad, mapping.button, mapping.pressure, 0xFF);
        }
    }
    HoldTrigger(pad, PAD_L2, PAD_PRESSURE_L2, SDL_GetGamepadAxis(gamepad, SDL_GAMEPAD_AXIS_LEFT_TRIGGER));
    HoldTrigger(pad, PAD_R2, PAD_PRESSURE_R2, SDL_GetGamepadAxis(gamepad, SDL_GAMEPAD_AXIS_RIGHT_TRIGGER));
    pad.left_x = StickFromAxis(SDL_GetGamepadAxis(gamepad, SDL_GAMEPAD_AXIS_LEFTX));
    pad.left_y = StickFromAxis(SDL_GetGamepadAxis(gamepad, SDL_GAMEPAD_AXIS_LEFTY));
    pad.right_x = StickFromAxis(SDL_GetGamepadAxis(gamepad, SDL_GAMEPAD_AXIS_RIGHTX));
    pad.right_y = StickFromAxis(SDL_GetGamepadAxis(gamepad, SDL_GAMEPAD_AXIS_RIGHTY));
    return pad;
}

PadState Input::Merge(const PadState& first, const PadState& second) {
    PadState pad = first;
    pad.buttons |= second.buttons;
    for (int i = 0; i < PAD_PRESSURE_COUNT; i++) {
        pad.pressure[i] = SDL_max(first.pressure[i], second.pressure[i]);
    }
    pad.left_x = MergeStick(first.left_x, second.left_x);
    pad.left_y = MergeStick(first.left_y, second.left_y);
    pad.right_x = MergeStick(first.right_x, second.right_x);
    pad.right_y = MergeStick(first.right_y, second.right_y);
    return pad;
}
