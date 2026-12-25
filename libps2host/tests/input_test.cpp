// Checks the input, from what SDL sees to what ReadPad gives. SDL virtual gamepads stand in for real ones.
#include "ps2host/input.h"

#include <string>
#include <vector>

#include <SDL3/SDL.h>

#include "ps2host/video.h"
#include "input/mapping.h"
#include "test.h"
#include "virtual_gamepad.h"

using namespace Ps2Host;

static std::vector<std::string> logged;

static void SDLCALL Log(void*, int, SDL_LogPriority, const char* message) {
    logged.push_back(message);
}

static bool Logged(const char* start) {
    for (const std::string& line : logged) {
        if (line.rfind(start, 0) == 0) {
            return true;
        }
    }
    return false;
}

static void Open() {
    IgnoreRealGamepads();
    RunHeadless();
    CHECK(OpenWindow("Test") && OpenInput());
}

static PadState Read(int port = 0) {
    PadState pad;
    CHECK(ReadPad(port, &pad));
    return pad;
}

static void TestKeyboard() {
    struct {
        SDL_Scancode key;
        int button;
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
        const PadState pad = FromKeyboard(keys);
        CHECK(pad.buttons == c.button);
        for (int i = 0; i < kPressureCount; i++) {
            CHECK(pad.pressure[i] == (i == c.pressure ? 0xFF : 0));
        }
        CHECK(pad.leftX == 0x80 && pad.leftY == 0x80 && pad.rightX == 0x80 && pad.rightY == 0x80);
    }

    bool keys[SDL_SCANCODE_COUNT] = {};
    keys[SDL_SCANCODE_W] = keys[SDL_SCANCODE_D] = keys[SDL_SCANCODE_F] = keys[SDL_SCANCODE_G] = true;
    PadState pad = FromKeyboard(keys);
    CHECK(pad.leftX == 0xFF && pad.leftY == 0 && pad.rightX == 0 && pad.rightY == 0xFF);
    CHECK(pad.buttons == 0);
    keys[SDL_SCANCODE_A] = true; // both directions at once cancel out
    pad = FromKeyboard(keys);
    CHECK(pad.leftX == 0x80);
}

static void TestMerge() {
    PadState first = EmptyPad();
    PadState second = EmptyPad();
    first.buttons = kPadCross;
    first.pressure[kPressureCross] = 0xFF;
    first.leftX = 0;
    second.buttons = kPadL2;
    second.pressure[kPressureL2] = 0x40;
    second.leftX = 0xFF;
    second.rightY = 0xC0;
    const PadState pad = Merge(first, second);
    CHECK(pad.buttons == (kPadCross | kPadL2));
    CHECK(pad.pressure[kPressureCross] == 0xFF && pad.pressure[kPressureL2] == 0x40);
    CHECK(pad.leftX == 0 && pad.rightY == 0xC0);
}

static void TestDescribe() {
    PadState pad = EmptyPad();
    CHECK(Describe(pad) == "nothing held");
    pad.buttons = kPadStart | kPadCross;
    pad.pressure[kPressureCross] = 200;
    pad.leftX = 0;
    pad.rightY = 255;
    CHECK(Describe(pad) == "start, cross 200, left stick 0 128, right stick 128 255");
}

static void CheckMotors() {
    Rumble rumble = {};
    Open();
    SDL_Joystick* first = AttachGamepad();
    SDL_Joystick* second = AttachGamepad(&rumble);
    CHECK(UpdateWindow());
    CHECK(rumble.calls == 0);
    SetPadMotors(1, true, 0x80);
    SetPadMotors(0, true, 0xFF); // it has none
    SetPadMotors(2, true, 0xFF);
    SetPadMotors(-1, true, 0xFF);
    CHECK(UpdateWindow());
    CHECK(rumble.big == 0x8080 && rumble.small == 0xFFFF && rumble.calls == 1);

    // They go on, for longer than SDL is asked to run them. How often it tells them so depends on the time that passes.
    for (int i = 0; i < 24; i++) {
        SDL_Delay(50);
        CHECK(UpdateWindow());
    }
    CHECK(rumble.big == 0x8080 && rumble.small == 0xFFFF);
    SetPadMotors(1, false, 1);
    CHECK(UpdateWindow());
    CHECK(rumble.big == 0x0101 && rumble.small == 0);
    SetPadMotors(1, false, 0);
    CHECK(UpdateWindow());
    CHECK(rumble.big == 0 && rumble.small == 0);

    // The next gamepad in the port doesn't go on where the last one stopped.
    SetPadMotors(1, true, 0xFF);
    Detach(second);
    CHECK(UpdateWindow());
    rumble = {};
    second = AttachGamepad(&rumble);
    CHECK(UpdateWindow());
    CHECK(rumble.calls == 0);

    // They stop with the program.
    SetPadMotors(1, true, 0xFF);
    CHECK(UpdateWindow());
    CHECK(rumble.big == 0xFFFF);
    CloseInput();
    CHECK(rumble.big == 0 && rumble.small == 0);
    Detach(first);
    Detach(second);
    CloseWindow();
}

static void TestGamepad() {
    PadState pad;
    Open();
    CHECK(UpdateWindow());
    // The keyboard is always there, so only the second port is empty.
    CHECK(IsPadConnected(0) && !IsPadConnected(1) && !IsPadConnected(2) && !IsPadConnected(-1));
    CHECK(!ReadPad(1, &pad) && pad.buttons == 0 && pad.leftX == kStickCentre);

    SDL_Joystick* first = AttachGamepad();
    SDL_Joystick* second = AttachGamepad();
    ReleaseTriggers(first);
    ReleaseTriggers(second);
    SDL_SetJoystickVirtualButton(second, SDL_GAMEPAD_BUTTON_SOUTH, true);
    SDL_SetJoystickVirtualAxis(first, SDL_GAMEPAD_AXIS_LEFTX, SDL_JOYSTICK_AXIS_MIN);
    CHECK(UpdateWindow());
    CHECK(Read(0).buttons == 0 && Read(0).leftX == 0);
    CHECK(Read(1).buttons == kPadCross && Read(1).pressure[kPressureCross] == 0xFF);

    // A trigger that's barely touched isn't held.
    SDL_SetJoystickVirtualAxis(first, SDL_GAMEPAD_AXIS_LEFT_TRIGGER, SDL_JOYSTICK_AXIS_MIN + 0x0800);
    SDL_SetJoystickVirtualAxis(first, SDL_GAMEPAD_AXIS_RIGHT_TRIGGER, 0);
    CHECK(UpdateWindow());
    CHECK(Read(0).buttons == kPadR2);
    Detach(second);
    CHECK(UpdateWindow());
    CHECK(!IsPadConnected(1));
    Detach(first);
    CloseInput();
    CloseWindow();
    CheckMotors();
}

// A press that ends before the next read still counts, once.
static void TestTaps() {
    Open();
    SDL_Joystick* joystick = AttachGamepad();
    ReleaseTriggers(joystick);
    CHECK(UpdateWindow());
    CHECK(Read().buttons == 0);
    SDL_SetJoystickVirtualButton(joystick, SDL_GAMEPAD_BUTTON_EAST, true);
    CHECK(UpdateWindow());
    SDL_SetJoystickVirtualButton(joystick, SDL_GAMEPAD_BUTTON_EAST, false);
    CHECK(UpdateWindow());
    CHECK(Read().buttons == kPadCircle);
    CHECK(Read().buttons == 0);

    SDL_Event key = {};
    key.type = SDL_EVENT_KEY_DOWN;
    key.key.scancode = SDL_SCANCODE_RETURN;
    SDL_PushEvent(&key);
    key.key.repeat = true;
    key.key.scancode = SDL_SCANCODE_K;
    SDL_PushEvent(&key);
    CHECK(UpdateWindow());
    CHECK(Read().buttons == kPadStart);
    CHECK(Read().buttons == 0);
    Detach(joystick);
    CloseInput();
    CloseWindow();
}

static void TestLog() {
    SDL_SetLogOutputFunction(Log, nullptr);
    LogInput(true);
    Open();
    SDL_Joystick* joystick = AttachGamepad();
    ReleaseTriggers(joystick);
    CHECK(UpdateWindow());
    CHECK(Logged("Pad 1: connected "));

    // A stick that barely moves isn't logged.
    const size_t before = logged.size();
    SDL_SetJoystickVirtualAxis(joystick, SDL_GAMEPAD_AXIS_LEFTX, 0x0300);
    CHECK(UpdateWindow());
    CHECK(logged.size() == before);
    SDL_SetJoystickVirtualAxis(joystick, SDL_GAMEPAD_AXIS_LEFTX, 0x1000);
    CHECK(UpdateWindow());
    CHECK(logged.size() == before + 1);
    Detach(joystick);
    CHECK(UpdateWindow());
    CHECK(Logged("Pad 1: gamepad disconnected"));
    CloseInput();
    CloseWindow();
}

int main(int argc, char** argv) {
    const TestCase cases[] = {{"keyboard", TestKeyboard}, {"merge", TestMerge}, {"describe", TestDescribe},
                              {"gamepad", TestGamepad},   {"taps", TestTaps},   {"log", TestLog}};
    return RunCase(cases, argc, argv);
}
