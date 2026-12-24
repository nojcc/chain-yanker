#include "input/input.h"

#include "input/mapping.h"

static SDL_Gamepad* sGamepads[PAD_PORTS];

// The pads as other threads see them.
static SDL_SpinLock sLock;
static bool sConnected[PAD_PORTS];
static PadState sPads[PAD_PORTS];

static void SetPad(int port, bool connected, const PadState& state) {
    SDL_LockSpinlock(&sLock);
    sConnected[port] = connected;
    sPads[port] = state;
    SDL_UnlockSpinlock(&sLock);
}

bool Input::Start() {
    return SDL_InitSubSystem(SDL_INIT_GAMEPAD);
}

// SDL sends an added event for every gamepad, including those already connected
// at startup. Each one takes the first free port.
void Input::HandleEvent(const SDL_Event& event) {
    if (event.type == SDL_EVENT_GAMEPAD_ADDED) {
        for (SDL_Gamepad*& gamepad : sGamepads) {
            if (gamepad == nullptr) {
                gamepad = SDL_OpenGamepad(event.gdevice.which);
                return;
            }
        }
    } else if (event.type == SDL_EVENT_GAMEPAD_REMOVED) {
        for (SDL_Gamepad*& gamepad : sGamepads) {
            if (gamepad != nullptr && SDL_GetGamepadID(gamepad) == event.gdevice.which) {
                SDL_CloseGamepad(gamepad);
                gamepad = nullptr;
            }
        }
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
