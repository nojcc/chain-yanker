#include "input/mapping.h"

namespace ChainYanker {
namespace {

struct ButtonMapping {
    const char* name;
    unsigned short button;
    int pressure; // -1 if the DualShock 2 doesn't measure this button's pressure
    SDL_Scancode key;
    SDL_GamepadButton gamepad;
};

// L2 and R2 are axes on SDL gamepads, so FromGamepad handles them separately.
constexpr ButtonMapping kButtons[] = {
    {"select", kPadSelect, -1, SDL_SCANCODE_BACKSPACE, SDL_GAMEPAD_BUTTON_BACK},
    {"start", kPadStart, -1, SDL_SCANCODE_RETURN, SDL_GAMEPAD_BUTTON_START},
    {"L3", kPadL3, -1, SDL_SCANCODE_2, SDL_GAMEPAD_BUTTON_LEFT_STICK},
    {"R3", kPadR3, -1, SDL_SCANCODE_4, SDL_GAMEPAD_BUTTON_RIGHT_STICK},
    {"up", kPadUp, kPressureUp, SDL_SCANCODE_UP, SDL_GAMEPAD_BUTTON_DPAD_UP},
    {"right", kPadRight, kPressureRight, SDL_SCANCODE_RIGHT, SDL_GAMEPAD_BUTTON_DPAD_RIGHT},
    {"down", kPadDown, kPressureDown, SDL_SCANCODE_DOWN, SDL_GAMEPAD_BUTTON_DPAD_DOWN},
    {"left", kPadLeft, kPressureLeft, SDL_SCANCODE_LEFT, SDL_GAMEPAD_BUTTON_DPAD_LEFT},
    {"L1", kPadL1, kPressureL1, SDL_SCANCODE_Q, SDL_GAMEPAD_BUTTON_LEFT_SHOULDER},
    {"R1", kPadR1, kPressureR1, SDL_SCANCODE_E, SDL_GAMEPAD_BUTTON_RIGHT_SHOULDER},
    {"L2", kPadL2, kPressureL2, SDL_SCANCODE_1, SDL_GAMEPAD_BUTTON_INVALID},
    {"R2", kPadR2, kPressureR2, SDL_SCANCODE_3, SDL_GAMEPAD_BUTTON_INVALID},
    {"triangle", kPadTriangle, kPressureTriangle, SDL_SCANCODE_I, SDL_GAMEPAD_BUTTON_NORTH},
    {"circle", kPadCircle, kPressureCircle, SDL_SCANCODE_L, SDL_GAMEPAD_BUTTON_EAST},
    {"cross", kPadCross, kPressureCross, SDL_SCANCODE_K, SDL_GAMEPAD_BUTTON_SOUTH},
    {"square", kPadSquare, kPressureSquare, SDL_SCANCODE_J, SDL_GAMEPAD_BUTTON_WEST},
};

// A trigger counts as held from this pressure on, so one that doesn't return
// exactly to zero isn't held forever.
constexpr unsigned char kTriggerThreshold = 0x20;

void Hold(PadState& pad, unsigned short button, int pressure, unsigned char amount) {
    pad.buttons |= button;
    if (pressure >= 0) {
        pad.pressure[pressure] = amount;
    }
}

unsigned char StickFromKeys(bool negative, bool positive) {
    if (negative == positive) {
        return kStickCentre;
    }
    return negative ? 0 : 0xFF;
}

unsigned char StickFromAxis(Sint16 value) {
    return static_cast<unsigned char>((value + 0x8000) >> 8);
}

void HoldTrigger(PadState& pad, unsigned short button, int pressure, Sint16 value) {
    const unsigned char amount = static_cast<unsigned char>(SDL_max(value, 0) >> 7);
    if (amount >= kTriggerThreshold) {
        Hold(pad, button, pressure, amount);
    }
}

unsigned char MergeStick(unsigned char first, unsigned char second) {
    return first != kStickCentre ? first : second;
}

} // namespace

PadState EmptyPad() {
    PadState pad = {};
    pad.rightX = pad.rightY = pad.leftX = pad.leftY = kStickCentre;
    return pad;
}

PadState FromKeyboard(const bool* keys) {
    PadState pad = EmptyPad();
    for (const ButtonMapping& mapping : kButtons) {
        if (keys[mapping.key]) {
            Hold(pad, mapping.button, mapping.pressure, 0xFF);
        }
    }
    pad.leftX = StickFromKeys(keys[SDL_SCANCODE_A], keys[SDL_SCANCODE_D]);
    pad.leftY = StickFromKeys(keys[SDL_SCANCODE_W], keys[SDL_SCANCODE_S]);
    pad.rightX = StickFromKeys(keys[SDL_SCANCODE_F], keys[SDL_SCANCODE_H]);
    pad.rightY = StickFromKeys(keys[SDL_SCANCODE_T], keys[SDL_SCANCODE_G]);
    return pad;
}

PadState FromGamepadButton(SDL_GamepadButton button) {
    PadState pad = EmptyPad();
    for (const ButtonMapping& mapping : kButtons) {
        if (button != SDL_GAMEPAD_BUTTON_INVALID && mapping.gamepad == button) {
            Hold(pad, mapping.button, mapping.pressure, 0xFF);
        }
    }
    return pad;
}

PadState FromGamepad(SDL_Gamepad* gamepad) {
    PadState pad = EmptyPad();
    for (const ButtonMapping& mapping : kButtons) {
        if (mapping.gamepad != SDL_GAMEPAD_BUTTON_INVALID && SDL_GetGamepadButton(gamepad, mapping.gamepad)) {
            Hold(pad, mapping.button, mapping.pressure, 0xFF);
        }
    }
    HoldTrigger(pad, kPadL2, kPressureL2, SDL_GetGamepadAxis(gamepad, SDL_GAMEPAD_AXIS_LEFT_TRIGGER));
    HoldTrigger(pad, kPadR2, kPressureR2, SDL_GetGamepadAxis(gamepad, SDL_GAMEPAD_AXIS_RIGHT_TRIGGER));
    pad.leftX = StickFromAxis(SDL_GetGamepadAxis(gamepad, SDL_GAMEPAD_AXIS_LEFTX));
    pad.leftY = StickFromAxis(SDL_GetGamepadAxis(gamepad, SDL_GAMEPAD_AXIS_LEFTY));
    pad.rightX = StickFromAxis(SDL_GetGamepadAxis(gamepad, SDL_GAMEPAD_AXIS_RIGHTX));
    pad.rightY = StickFromAxis(SDL_GetGamepadAxis(gamepad, SDL_GAMEPAD_AXIS_RIGHTY));
    return pad;
}

PadState Merge(const PadState& first, const PadState& second) {
    PadState pad = first;
    pad.buttons |= second.buttons;
    for (int i = 0; i < kPressureCount; i++) {
        pad.pressure[i] = SDL_max(first.pressure[i], second.pressure[i]);
    }
    pad.leftX = MergeStick(first.leftX, second.leftX);
    pad.leftY = MergeStick(first.leftY, second.leftY);
    pad.rightX = MergeStick(first.rightX, second.rightX);
    pad.rightY = MergeStick(first.rightY, second.rightY);
    return pad;
}

std::string Describe(const PadState& pad) {
    std::string text;
    const auto add = [&text](const std::string& part) { text += (text.empty() ? "" : ", ") + part; };
    for (const ButtonMapping& mapping : kButtons) {
        if (pad.buttons & mapping.button) {
            const bool measured = mapping.pressure >= 0;
            add(mapping.name + (measured ? " " + std::to_string(pad.pressure[mapping.pressure]) : ""));
        }
    }
    const auto addStick = [&add](const char* name, unsigned char x, unsigned char y) {
        if (x != kStickCentre || y != kStickCentre) {
            add(name + (" " + std::to_string(x)) + " " + std::to_string(y));
        }
    };
    addStick("left stick", pad.leftX, pad.leftY);
    addStick("right stick", pad.rightX, pad.rightY);
    return text.empty() ? "nothing held" : text;
}

} // namespace ChainYanker
