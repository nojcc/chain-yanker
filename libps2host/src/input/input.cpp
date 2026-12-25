#include "ps2host/input.h"

#include "input/input.h"

#include "input/mapping.h"

namespace Ps2Host {

static SDL_Gamepad* sGamepads[kPadPorts];

// The pads as other threads see them.
static SDL_SpinLock sLock;
static bool sConnected[kPadPorts];
static PadState sPads[kPadPorts];

// Buttons that went down since the pad was last read.
static PadState sPressed[kPadPorts] = {EmptyPad(), EmptyPad()};

// How strong each motor should be, as SDL counts it.
struct Motors {
    Uint16 big;
    Uint16 small;
};
static Motors sMotors[kPadPorts];

static bool sLog;
static PadState sLogged[kPadPorts];

static void SetPad(int port, bool connected, const PadState& state) {
    SDL_LockSpinlock(&sLock);
    sConnected[port] = connected;
    sPads[port] = state;
    if (!connected) {
        sPressed[port] = EmptyPad();
        sMotors[port] = {};
    }
    SDL_UnlockSpinlock(&sLock);
}

static void AddPress(int port, const PadState& press) {
    SDL_LockSpinlock(&sLock);
    sPressed[port] = Merge(sPressed[port], press);
    SDL_UnlockSpinlock(&sLock);
}

// Sticks and triggers are never quite still, so small movements aren't logged.
static bool Moved(unsigned char before, unsigned char after) {
    return SDL_abs(before - after) >= 8;
}

static void LogPad(int port, const PadState& pad) {
    const PadState& before = sLogged[port];
    bool changed = pad.buttons != before.buttons || Moved(before.leftX, pad.leftX) || Moved(before.leftY, pad.leftY) ||
                   Moved(before.rightX, pad.rightX) || Moved(before.rightY, pad.rightY);
    for (int i = 0; i < kPressureCount; i++) {
        changed = changed || Moved(before.pressure[i], pad.pressure[i]);
    }
    if (changed) {
        SDL_Log("Pad %d: %s", port + 1, Describe(pad).c_str());
        sLogged[port] = pad;
    }
}

void LogInput(bool log) {
    sLog = log;
}

bool OpenInput() {
    for (int port = 0; port < kPadPorts; port++) {
        sLogged[port] = EmptyPad();
        SetPad(port, false, EmptyPad());
    }
    if (!SDL_InitSubSystem(SDL_INIT_GAMEPAD)) {
        SDL_LogWarn(SDL_LOG_CATEGORY_INPUT, "Gamepads are unavailable: %s", SDL_GetError());
        return false;
    }
    return true;
}

// SDL sends an added event for every gamepad, including those already connected
// at startup. Each one takes the first free port.
void HandleInputEvent(const SDL_Event& event) {
    if (event.type == SDL_EVENT_GAMEPAD_ADDED) {
        for (int port = 0; port < kPadPorts; port++) {
            if (sGamepads[port] == nullptr) {
                sGamepads[port] = SDL_OpenGamepad(event.gdevice.which);
                if (sLog && sGamepads[port] != nullptr) {
                    const char* name = SDL_GetGamepadName(sGamepads[port]);
                    SDL_Log("Pad %d: connected %s", port + 1, name != nullptr ? name : "a gamepad");
                } else if (sLog) {
                    SDL_Log("A gamepad can't be opened: %s", SDL_GetError());
                }
                return;
            }
        }
    } else if (event.type == SDL_EVENT_GAMEPAD_REMOVED) {
        for (int port = 0; port < kPadPorts; port++) {
            if (sGamepads[port] != nullptr && SDL_GetGamepadID(sGamepads[port]) == event.gdevice.which) {
                SDL_CloseGamepad(sGamepads[port]);
                sGamepads[port] = nullptr;
                SetPadMotors(port, false, 0);
                if (sLog) {
                    SDL_Log("Pad %d: gamepad disconnected", port + 1);
                }
            }
        }
    } else if (event.type == SDL_EVENT_KEY_DOWN && !event.key.repeat) {
        bool keys[SDL_SCANCODE_COUNT] = {};
        keys[event.key.scancode] = true;
        AddPress(0, FromKeyboard(keys));
    } else if (event.type == SDL_EVENT_GAMEPAD_BUTTON_DOWN) {
        for (int port = 0; port < kPadPorts; port++) {
            if (sGamepads[port] != nullptr && SDL_GetGamepadID(sGamepads[port]) == event.gbutton.which) {
                AddPress(port, FromGamepadButton(static_cast<SDL_GamepadButton>(event.gbutton.button)));
            }
        }
    } else if (event.type == SDL_EVENT_JOYSTICK_ADDED && sLog && !SDL_IsGamepad(event.jdevice.which)) {
        const char* name = SDL_GetJoystickNameForID(event.jdevice.which);
        SDL_Log("%s is connected, but SDL doesn't know its buttons, so it can't be used",
                name != nullptr ? name : "A controller");
    }
}

// SDL runs the motors for a time, so this asks for them again on every update.
static void DriveMotors(int port) {
    constexpr Uint32 kTime = 1000; // in milliseconds
    static Motors sent[kPadPorts];
    SDL_LockSpinlock(&sLock);
    const Motors motors = sMotors[port];
    SDL_UnlockSpinlock(&sLock);
    const bool isOn = motors.big != 0 || motors.small != 0;
    if (sGamepads[port] != nullptr && (isOn || sent[port].big != 0 || sent[port].small != 0)) {
        SDL_RumbleGamepad(sGamepads[port], motors.big, motors.small, kTime);
    }
    sent[port] = motors;
}

// The keyboard always drives the first port, so that port always has a pad.
void UpdateInput() {
    for (int port = 0; port < kPadPorts; port++) {
        PadState pad = sGamepads[port] != nullptr ? FromGamepad(sGamepads[port]) : EmptyPad();
        if (port == 0) {
            pad = Merge(FromKeyboard(SDL_GetKeyboardState(nullptr)), pad);
        }
        SetPad(port, port == 0 || sGamepads[port] != nullptr, pad);
        DriveMotors(port);
        if (sLog) {
            LogPad(port, pad);
        }
    }
}

void CloseInput() {
    for (int port = 0; port < kPadPorts; port++) {
        if (sGamepads[port] != nullptr) {
            SDL_RumbleGamepad(sGamepads[port], 0, 0, 0);
        }
        SDL_CloseGamepad(sGamepads[port]);
        sGamepads[port] = nullptr;
        SetPad(port, false, EmptyPad());
    }
}

bool IsPadConnected(int port) {
    if (port < 0 || port >= kPadPorts) {
        return false;
    }
    SDL_LockSpinlock(&sLock);
    const bool connected = sConnected[port];
    SDL_UnlockSpinlock(&sLock);
    return connected;
}

bool ReadPad(int port, PadState* state) {
    *state = EmptyPad();
    if (port < 0 || port >= kPadPorts) {
        return false;
    }
    SDL_LockSpinlock(&sLock);
    const bool connected = sConnected[port];
    if (connected) {
        *state = Merge(sPads[port], sPressed[port]);
    }
    sPressed[port] = EmptyPad();
    SDL_UnlockSpinlock(&sLock);
    return connected;
}

void SetPadMotors(int port, bool isSmallOn, unsigned char big) {
    if (port < 0 || port >= kPadPorts) {
        return;
    }
    SDL_LockSpinlock(&sLock);
    sMotors[port] = {static_cast<Uint16>(big * 0x101), static_cast<Uint16>(isSmallOn ? 0xFFFF : 0)};
    SDL_UnlockSpinlock(&sLock);
}

} // namespace Ps2Host
