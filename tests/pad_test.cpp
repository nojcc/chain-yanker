// Checks the pad mapping, from SDL's input to what the PS2 pad functions return.
// Runs without a window. An SDL virtual gamepad stands in for a real one.
#include <cstdio>
#include <cstring>
#include <string>
#include <vector>

#include <SDL3/SDL.h>
#include <SDL3/SDL_main.h>

#include "input/mapping.h"
#include "libps2/cri.h"
#include "libps2/files.h"
#include "libps2/pad.h"
#include "libps2/sde.h"
#include "libps2/sif.h"
#include "platform/platform.h"

static int sFailures;
static std::vector<std::string> sLog;

#define CHECK(condition)                                                                                               \
    do {                                                                                                               \
        if (!(condition)) {                                                                                            \
            std::fprintf(stderr, "%s:%d: failed: %s\n", __FILE__, __LINE__, #condition);                               \
            sFailures++;                                                                                               \
        }                                                                                                              \
    } while (0)

static void SDLCALL Record(void*, int, SDL_LogPriority, const char* message) {
    sLog.push_back(message);
}

static int CountLogged(const char* message) {
    int count = 0;
    for (const std::string& line : sLog) {
        count += line == message;
    }
    return count;
}

static bool SameBytes(const unsigned char* data, std::vector<unsigned char> expected) {
    expected.resize(32);
    return std::memcmp(data, expected.data(), expected.size()) == 0;
}

static void TestKeyboard() {
    struct {
        SDL_Scancode key;
        uint16_t button;
        int pressure;
    } const cases[] = {
        {SDL_SCANCODE_BACKSPACE, 0x0001, -1}, {SDL_SCANCODE_2, 0x0002, -1},   {SDL_SCANCODE_4, 0x0004, -1},
        {SDL_SCANCODE_RETURN, 0x0008, -1},    {SDL_SCANCODE_UP, 0x0010, 2},   {SDL_SCANCODE_RIGHT, 0x0020, 0},
        {SDL_SCANCODE_DOWN, 0x0040, 3},       {SDL_SCANCODE_LEFT, 0x0080, 1}, {SDL_SCANCODE_1, 0x0100, 10},
        {SDL_SCANCODE_3, 0x0200, 11},         {SDL_SCANCODE_Q, 0x0400, 8},    {SDL_SCANCODE_E, 0x0800, 9},
        {SDL_SCANCODE_I, 0x1000, 4},          {SDL_SCANCODE_L, 0x2000, 5},    {SDL_SCANCODE_K, 0x4000, 6},
        {SDL_SCANCODE_J, 0x8000, 7},
    };
    for (const auto& c : cases) {
        bool keys[SDL_SCANCODE_COUNT] = {};
        keys[c.key] = true;
        const PadState pad = Input::FromKeyboard(keys);
        CHECK(pad.buttons == c.button);
        for (int i = 0; i < PAD_PRESSURE_COUNT; i++) {
            CHECK(pad.pressure[i] == (i == c.pressure ? 0xFF : 0));
        }
        CHECK(pad.left_x == 0x80 && pad.left_y == 0x80 && pad.right_x == 0x80 && pad.right_y == 0x80);
    }

    bool keys[SDL_SCANCODE_COUNT] = {};
    keys[SDL_SCANCODE_W] = keys[SDL_SCANCODE_D] = keys[SDL_SCANCODE_F] = keys[SDL_SCANCODE_G] = true;
    PadState pad = Input::FromKeyboard(keys);
    CHECK(pad.left_x == 0xFF && pad.left_y == 0 && pad.right_x == 0 && pad.right_y == 0xFF);
    CHECK(pad.buttons == 0);
    keys[SDL_SCANCODE_A] = true; // both directions at once cancel out
    pad = Input::FromKeyboard(keys);
    CHECK(pad.left_x == 0x80);
}

static void TestMerge() {
    PadState first = Input::EmptyPad();
    PadState second = Input::EmptyPad();
    first.buttons = PAD_CROSS;
    first.pressure[PAD_PRESSURE_CROSS] = 0xFF;
    first.left_x = 0;
    second.buttons = PAD_L2;
    second.pressure[PAD_PRESSURE_L2] = 0x40;
    second.left_x = 0xFF;
    second.right_y = 0xC0;
    const PadState pad = Input::Merge(first, second);
    CHECK(pad.buttons == (PAD_CROSS | PAD_L2));
    CHECK(pad.pressure[PAD_PRESSURE_CROSS] == 0xFF && pad.pressure[PAD_PRESSURE_L2] == 0x40);
    CHECK(pad.left_x == 0 && pad.right_y == 0xC0);
}

static void TestDescribe() {
    PadState pad = Input::EmptyPad();
    CHECK(Input::Describe(pad) == "nothing held");
    pad.buttons = PAD_START | PAD_CROSS;
    pad.pressure[PAD_PRESSURE_CROSS] = 200;
    pad.left_x = 0;
    pad.right_y = 255;
    CHECK(Input::Describe(pad) == "start, cross 200, left stick 0 128, right stick 128 255");
}

static SDL_Joystick* AttachGamepad() {
    SDL_VirtualJoystickDesc desc;
    SDL_INIT_INTERFACE(&desc);
    desc.type = SDL_JOYSTICK_TYPE_GAMEPAD;
    desc.naxes = SDL_GAMEPAD_AXIS_COUNT;
    desc.nbuttons = SDL_GAMEPAD_BUTTON_COUNT;
    return SDL_OpenJoystick(SDL_AttachVirtualJoystick(&desc));
}

static void Detach(SDL_Joystick* joystick) {
    SDL_DetachVirtualJoystick(SDL_GetJoystickID(joystick));
    SDL_CloseJoystick(joystick);
}

static void ReleaseTriggers(SDL_Joystick* joystick) {
    SDL_SetJoystickVirtualAxis(joystick, SDL_GAMEPAD_AXIS_LEFT_TRIGGER, SDL_JOYSTICK_AXIS_MIN);
    SDL_SetJoystickVirtualAxis(joystick, SDL_GAMEPAD_AXIS_RIGHT_TRIGGER, SDL_JOYSTICK_AXIS_MIN);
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
    CHECK(Platform::Update());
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
    CHECK(Platform::Update());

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
    CHECK(Platform::Update());
    CHECK(func_00397D20(0, 0, data) == 32);
    CHECK(data[18] >= 0x7F && data[18] <= 0x80);
    data[18] = 0;
    CHECK(SameBytes(data, {0, 0x79, 0x7F, 0xBE, 0x80, 0xFF, 0x00, 0x80, 0, 0xFF, 0, 0, 0, 0, 0xFF, 0}));

    // A trigger that is barely touched isn't held.
    SDL_SetJoystickVirtualAxis(joystick, SDL_GAMEPAD_AXIS_LEFT_TRIGGER, SDL_JOYSTICK_AXIS_MIN + 0x0800);
    CHECK(Platform::Update());
    CHECK(func_00397D20(0, 0, data) == 32);
    CHECK(data[3] == 0xBF && data[18] == 0);

    // The second gamepad takes the second port, which goes back to digital mode
    // when it's unplugged.
    SDL_Joystick* second = AttachGamepad();
    ReleaseTriggers(second);
    CHECK(Platform::Update());
    CHECK(scePadGetState(1, 0) == 6);
    CHECK(scePadSetMainMode(1, 0, 1, 3) == 1);
    CHECK(scePadInfoMode(1, 0, 1, 0) == 7);
    Detach(second);
    CHECK(Platform::Update());
    CHECK(scePadGetState(1, 0) == 0);
    second = AttachGamepad();
    ReleaseTriggers(second);
    CHECK(Platform::Update());
    CHECK(scePadInfoMode(1, 0, 1, 0) == 4);
    Detach(second);
    Detach(joystick);
}

// The game waits in a loop on these functions until they return a certain value.
static void TestWaitsEnd() {
    CHECK(func_00323000(0) == 3);
    CHECK(func_003244C8(nullptr) == 3);
    CHECK(SdeIssEndCheck() != 1);
    CHECK(sceSifLoadModule("", 0, nullptr) >= 0);
    CHECK(SifDmaStat(0) < 0);
}

static void TestLogging() {
    CHECK(CountLogged("PS2 stand-in: sceCdSync") == 0);
    CHECK(sceCdSync(0) == 0);
    CHECK(sceCdSync(0) == 0);
    CHECK(CountLogged("PS2 stand-in: sceCdSync") == 1);
    CHECK(CountLogged("PS2 stand-in: scePadInit") == 1);
    CHECK(CountLogged("PS2 stand-in: func_00397D20") == 1);
}

static bool Logged(const char* start) {
    for (const std::string& line : sLog) {
        if (line.rfind(start, 0) == 0) {
            return true;
        }
    }
    return false;
}

static void TestInputLog() {
    CHECK(Logged("Pad 1: connected "));
    CHECK(Logged("Pad 1: left 255, L2 "));
    CHECK(Logged("Pad 2: connected "));
    CHECK(Logged("Pad 2: gamepad disconnected"));

    // A stick that barely moves isn't logged.
    SDL_Joystick* joystick = AttachGamepad();
    ReleaseTriggers(joystick);
    CHECK(Platform::Update());
    const size_t before = sLog.size();
    SDL_SetJoystickVirtualAxis(joystick, SDL_GAMEPAD_AXIS_LEFTX, 0x0300);
    CHECK(Platform::Update());
    CHECK(sLog.size() == before);
    SDL_SetJoystickVirtualAxis(joystick, SDL_GAMEPAD_AXIS_LEFTX, 0x1000);
    CHECK(Platform::Update());
    CHECK(sLog.size() == before + 1);
    Detach(joystick);
}

int main(int, char**) {
    SDL_SetLogOutputFunction(Record, nullptr);
    // Ignore real gamepads, which would take a port.
    SDL_SetHint(SDL_HINT_JOYSTICK_HIDAPI, "0");
    SDL_SetHint(SDL_HINT_JOYSTICK_MFI, "0");
    SDL_SetHint(SDL_HINT_JOYSTICK_IOKIT, "0");

    TestKeyboard();
    TestMerge();
    TestDescribe();

    Platform::Options options;
    options.headless = true;
    options.logInput = true;
    CHECK(Platform::Start(options));
    TestPadFunctions();
    TestWaitsEnd();
    TestLogging();
    TestInputLog();

    SDL_Event quit = {};
    quit.type = SDL_EVENT_QUIT;
    SDL_PushEvent(&quit);
    CHECK(!Platform::Update());
    Platform::Stop();

    if (sFailures == 0) {
        std::puts("ok");
    }
    return sFailures == 0 ? 0 : 1;
}
