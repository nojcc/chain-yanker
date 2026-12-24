// Checks what the PS2 pad functions return, on SDL virtual gamepads and without a
// window, and what's recorded about the functions that do nothing yet.
#include <cstdio>
#include <cstring>
#include <vector>

#include <SDL3/SDL.h>
#include <SDL3/SDL_main.h>

#include "bindings/cri.h"
#include "bindings/files.h"
#include "bindings/pad.h"
#include "bindings/sde.h"
#include "bindings/sif.h"
#include "bindings/system.h"
#include "chainyanker/input.h"
#include "chainyanker/record.h"
#include "chainyanker/video.h"
#include "virtual_gamepad.h"

static int sFailures;

#define CHECK(condition)                                                                                               \
    do {                                                                                                               \
        if (!(condition)) {                                                                                            \
            std::fprintf(stderr, "%s:%d: failed: %s\n", __FILE__, __LINE__, #condition);                               \
            sFailures++;                                                                                               \
        }                                                                                                              \
    } while (0)

static bool SameBytes(const unsigned char* data, std::vector<unsigned char> expected) {
    expected.resize(32);
    return std::memcmp(data, expected.data(), expected.size()) == 0;
}

static void TestPadFunctions() {
    unsigned char data[32];

    CHECK(scePadInit(0) == 1);
    CHECK(scePadGetState(0, 0) == 0x63); // not open yet
    CHECK(scePadPortOpen(0, 0, nullptr) == 1);
    CHECK(scePadPortOpen(1, 0, nullptr) == 1);
    CHECK(scePadPortOpen(2, 0, nullptr) == 0);
    CHECK(scePadPortOpen(0, 1, nullptr) == 0);

    // The keyboard is always there, so only the second port is empty.
    CHECK(ChainYanker::UpdateWindow());
    CHECK(scePadGetState(0, 0) == 6);
    CHECK(scePadGetState(1, 0) == 0);
    CHECK(func_00397D20(1, 0, data) == 0);
    CHECK(scePadInfoMode(1, 0, 1, 0) == 0);

    SDL_Joystick* joystick = AttachGamepad();
    CHECK(joystick != nullptr);
    if (joystick == nullptr) {
        return;
    }
    ReleaseTriggers(joystick);
    CHECK(ChainYanker::UpdateWindow());

    // The pad starts in digital mode.
    CHECK(scePadInfoMode(0, 0, 1, 0) == 4);
    CHECK(func_00397D20(0, 0, data) == 32);
    CHECK(SameBytes(data, {0, 0x41, 0xFF, 0xFF}));

    CHECK(scePadInfoMode(0, 0, 4, -1) == 2);
    CHECK(scePadInfoMode(0, 0, 4, 1) == 7);
    CHECK(scePadSetMainMode(0, 0, 1, 3) == 1);
    CHECK(scePadGetReqState(0, 0) == 0);
    CHECK(scePadInfoMode(0, 0, 1, 0) == 7);
    CHECK(func_00397D20(0, 0, data) == 32);
    CHECK(SameBytes(data, {0, 0x73, 0xFF, 0xFF, 0x80, 0x80, 0x80, 0x80}));

    CHECK(scePadInfoPressMode(0, 0) == 1);
    CHECK(scePadEnterPressMode(0, 0) == 1);

    // Cross, d-pad left, half of L2, left stick fully left, right stick fully down.
    SDL_SetJoystickVirtualButton(joystick, SDL_GAMEPAD_BUTTON_SOUTH, true);
    SDL_SetJoystickVirtualButton(joystick, SDL_GAMEPAD_BUTTON_DPAD_LEFT, true);
    SDL_SetJoystickVirtualAxis(joystick, SDL_GAMEPAD_AXIS_LEFT_TRIGGER, 0);
    SDL_SetJoystickVirtualAxis(joystick, SDL_GAMEPAD_AXIS_LEFTX, SDL_JOYSTICK_AXIS_MIN);
    SDL_SetJoystickVirtualAxis(joystick, SDL_GAMEPAD_AXIS_RIGHTY, SDL_JOYSTICK_AXIS_MAX);
    CHECK(ChainYanker::UpdateWindow());
    CHECK(func_00397D20(0, 0, data) == 32);
    CHECK(data[18] >= 0x7F && data[18] <= 0x80);
    data[18] = 0;
    CHECK(SameBytes(data, {0, 0x79, 0x7F, 0xBE, 0x80, 0xFF, 0x00, 0x80, 0, 0xFF, 0, 0, 0, 0, 0xFF, 0}));

    // A trigger that is barely touched isn't held.
    SDL_SetJoystickVirtualAxis(joystick, SDL_GAMEPAD_AXIS_LEFT_TRIGGER, SDL_JOYSTICK_AXIS_MIN + 0x0800);
    CHECK(ChainYanker::UpdateWindow());
    CHECK(func_00397D20(0, 0, data) == 32);
    CHECK(data[3] == 0xBF && data[18] == 0);

    // The second gamepad takes the second port, which goes back to digital mode
    // when it's unplugged.
    SDL_Joystick* second = AttachGamepad();
    ReleaseTriggers(second);
    CHECK(ChainYanker::UpdateWindow());
    CHECK(scePadGetState(1, 0) == 6);
    CHECK(scePadSetMainMode(1, 0, 1, 3) == 1);
    CHECK(scePadInfoMode(1, 0, 1, 0) == 7);
    Detach(second);
    CHECK(ChainYanker::UpdateWindow());
    CHECK(scePadGetState(1, 0) == 0);
    second = AttachGamepad();
    ReleaseTriggers(second);
    CHECK(ChainYanker::UpdateWindow());
    CHECK(scePadInfoMode(1, 0, 1, 0) == 4);
    Detach(second);
    Detach(joystick);
}

// The game waits in a loop on these functions until they return a certain value.
static void TestWaitsEnd() {
    CHECK(func_003244C8(nullptr) == 3);
    CHECK(SdeIssEndCheck() != 1);
    CHECK(sceSifLoadModule("", 0, nullptr) >= 0);
    CHECK(SifDmaStat(0) < 0);
}

static void TestRecords() {
    ChainYanker::CallRecord record;
    const ChainYanker::Function* function = ChainYanker::FindFunction("sceCdSync");
    CHECK(function != nullptr && function->provider == nullptr);
    CHECK(!ChainYanker::GetCallRecord("sceCdSync", &record));
    CHECK(sceCdSync(0) == 0);
    CHECK(sceCdSync(16) == 0);
    CHECK(ChainYanker::GetCallRecord("sceCdSync", &record));
    CHECK(record.count == 2 && record.argumentCount == 1 && record.arguments[0] == 16);
    // The ones that work aren't recorded.
    function = ChainYanker::FindFunction("scePadInit");
    CHECK(function != nullptr && function->provider != nullptr);
    CHECK(!ChainYanker::GetCallRecord("scePadInit", &record));
}

int main(int, char**) {
    IgnoreRealGamepads();
    Ps2_InstallFunctions();
    ChainYanker::RunHeadless();
    CHECK(ChainYanker::OpenWindow("Test") && ChainYanker::OpenInput());
    TestPadFunctions();
    TestWaitsEnd();
    TestRecords();
    ChainYanker::CloseInput();
    ChainYanker::CloseWindow();
    return sFailures == 0 ? 0 : 1;
}
