#include "input/input.h"

#include "input/mapping.h"

static SDL_Gamepad* sGamepads[PAD_PORTS];

// The pads as other threads see them.
static SDL_SpinLock sLock;
static bool sConnected[PAD_PORTS];
static PadState sPads[PAD_PORTS];

static bool sLog;
static PadState sLogged[PAD_PORTS];

static void SetPad(int port, bool connected, const PadState& state) {
    SDL_LockSpinlock(&sLock);
    sConnected[port] = connected;
    sPads[port] = state;
    SDL_UnlockSpinlock(&sLock);
}

// Sticks and triggers are never quite still, so small movements aren't logged.
static bool Moved(uint8_t before, uint8_t after) {
    return SDL_abs(before - after) >= 8;
}

static void LogPad(int port, const PadState& pad) {
    const PadState& before = sLogged[port];
    bool changed = pad.buttons != before.buttons || Moved(before.left_x, pad.left_x) ||
                   Moved(before.left_y, pad.left_y) || Moved(before.right_x, pad.right_x) ||
                   Moved(before.right_y, pad.right_y);
    for (int i = 0; i < PAD_PRESSURE_COUNT; i++) {
        changed = changed || Moved(before.pressure[i], pad.pressure[i]);
    }
    if (changed) {
        SDL_Log("Pad %d: %s", port + 1, Input::Describe(pad).c_str());
        sLogged[port] = pad;
    }
}

bool Input::Start(bool log) {
    sLog = log;
    for (PadState& logged : sLogged) {
        logged = EmptyPad();
    }
    return SDL_InitSubSystem(SDL_INIT_GAMEPAD);
}

// SDL sends an added event for every gamepad, including those already connected
// at startup. Each one takes the first free port.
void Input::HandleEvent(const SDL_Event& event) {
    if (event.type == SDL_EVENT_GAMEPAD_ADDED) {
        for (int port = 0; port < PAD_PORTS; port++) {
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
        for (int port = 0; port < PAD_PORTS; port++) {
            if (sGamepads[port] != nullptr && SDL_GetGamepadID(sGamepads[port]) == event.gdevice.which) {
                SDL_CloseGamepad(sGamepads[port]);
                sGamepads[port] = nullptr;
                if (sLog) {
                    SDL_Log("Pad %d: gamepad disconnected", port + 1);
                }
            }
        }
    } else if (event.type == SDL_EVENT_JOYSTICK_ADDED && sLog && !SDL_IsGamepad(event.jdevice.which)) {
        const char* name = SDL_GetJoystickNameForID(event.jdevice.which);
        SDL_Log("%s is connected, but SDL doesn't know its buttons, so it can't be used",
                name != nullptr ? name : "A controller");
    }
}

// The keyboard always drives the first port, so that port always has a pad.
void Input::Update() {
    for (int port = 0; port < PAD_PORTS; port++) {
        PadState pad = sGamepads[port] != nullptr ? FromGamepad(sGamepads[port]) : EmptyPad();
        if (port == 0) {
            pad = Merge(FromKeyboard(SDL_GetKeyboardState(nullptr)), pad);
        }
        SetPad(port, port == 0 || sGamepads[port] != nullptr, pad);
        if (sLog) {
            LogPad(port, pad);
        }
    }
}

void Input::Stop() {
    for (int port = 0; port < PAD_PORTS; port++) {
        SDL_CloseGamepad(sGamepads[port]);
        sGamepads[port] = nullptr;
        SetPad(port, false, EmptyPad());
    }
}

bool Platform_GetPad(int port, PadState* state) {
    *state = Input::EmptyPad();
    if (port < 0 || port >= PAD_PORTS) {
        return false;
    }
    SDL_LockSpinlock(&sLock);
    const bool connected = sConnected[port];
    if (connected) {
        *state = sPads[port];
    }
    SDL_UnlockSpinlock(&sLock);
    return connected;
}
