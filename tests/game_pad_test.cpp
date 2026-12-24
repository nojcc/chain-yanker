// Checks the game's pad state, from a gamepad's input to what the game reads. Runs
// without a window. An SDL virtual gamepad stands in for a real one, and the
// expected values are worked out by hand.
#include <cmath>
#include <cstring>
#include <vector>

#include <SDL3/SDL.h>
#include <SDL3/SDL_main.h>

#include "made_up_game.h"
#include "chainyanker/input.h"
#include "chainyanker/video.h"
#include "copy/copy.h"
#include "virtual_gamepad.h"

#include "game/decomp.h"

extern "C" {
#include "game/data.h"
#include "game/pad.h"
#include "godhand/PadRec.h"
#include "godhand/cCamera.h"
#include "godhand/gameWork.h"

void func_0031A718(void* pads);
extern struct cCamera* D_005CAFF0;
extern int D_00755800, D_00755804;
extern char* D_00755840;
extern long long D_003C3D38, D_003C3D40, D_003C3D48;
}

static const float kPi = 3.1415927f;

static SDL_Joystick* sGamepad;

// The game work starts with both pads' input, then has the first one's record.
static const PadInput& Input(int pad = 0) {
    return reinterpret_cast<const PadInput*>(&D_007474A0)[pad];
}

static const PadRec& Rec() {
    return *reinterpret_cast<const PadRec*>(reinterpret_cast<const char*>(&D_007474A0) + 0x178);
}

static void Frame() {
    CHECK(ChainYanker::UpdateWindow());
    func_002BE200(D_005E8140);
}

static void Hold(SDL_GamepadButton button, bool held) {
    SDL_SetJoystickVirtualButton(sGamepad, button, held);
}

// Moves a stick to where the PS2 pad would send this byte.
static void Push(SDL_GamepadAxis axis, int byte) {
    SDL_SetJoystickVirtualAxis(sGamepad, axis, static_cast<Sint16>(SDL_JOYSTICK_AXIS_MIN + byte * 257));
}

static void PushLeft(int x, int y) {
    Push(SDL_GAMEPAD_AXIS_LEFTX, x);
    Push(SDL_GAMEPAD_AXIS_LEFTY, y);
    Frame();
}

static void PushRight(int x, int y) {
    Push(SDL_GAMEPAD_AXIS_RIGHTX, x);
    Push(SDL_GAMEPAD_AXIS_RIGHTY, y);
    Frame();
}

static bool Near(float a, float b) {
    return std::fabs(a - b) < 0.0001f;
}

// The game sets the pad up over 10 frames: analog mode, vibration, then pressure.
// It ignores the buttons until that's done.
static void TestSetup() {
    func_0031A718(D_005E8140);
    Hold(SDL_GAMEPAD_BUTTON_SOUTH, true);
    for (int i = 0; i < 10; i++) {
        Frame();
        CHECK(Input().held == 0 && Rec().held == 0 && Rec().pressed == 0);
        CHECK(Input().connected);
        CHECK(Input().leftX == 0 && Input().leftY == 0 && Input().rightX == 0 && Input().rightY == 0);
    }
    Frame();
    CHECK(Input().held == HELD_CROSS && Input().pressed == HELD_CROSS);
    CHECK(Rec().pressed == PadBits(HELD_CROSS));
    Hold(SDL_GAMEPAD_BUTTON_SOUTH, false);
    Frame();
    Frame();
}

// Each button for three frames: pressed, held and released.
static void TestButtons() {
    const struct {
        SDL_GamepadButton button;
        unsigned int held;
        int pressure; // its place in the record's analog bytes
    } cases[] = {
        {SDL_GAMEPAD_BUTTON_NORTH, HELD_TRIANGLE, 8},    {SDL_GAMEPAD_BUTTON_EAST, HELD_CIRCLE, 11},
        {SDL_GAMEPAD_BUTTON_SOUTH, HELD_CROSS, 9},       {SDL_GAMEPAD_BUTTON_WEST, HELD_SQUARE, 10},
        {SDL_GAMEPAD_BUTTON_LEFT_SHOULDER, HELD_L1, 12}, {SDL_GAMEPAD_BUTTON_RIGHT_SHOULDER, HELD_R1, 13},
        {SDL_GAMEPAD_BUTTON_BACK, HELD_SELECT, -1},      {SDL_GAMEPAD_BUTTON_LEFT_STICK, HELD_L3, -1},
        {SDL_GAMEPAD_BUTTON_RIGHT_STICK, HELD_R3, -1},   {SDL_GAMEPAD_BUTTON_START, HELD_START, -1},
        {SDL_GAMEPAD_BUTTON_DPAD_UP, HELD_UP, 4},        {SDL_GAMEPAD_BUTTON_DPAD_RIGHT, HELD_RIGHT, 7},
        {SDL_GAMEPAD_BUTTON_DPAD_DOWN, HELD_DOWN, 5},    {SDL_GAMEPAD_BUTTON_DPAD_LEFT, HELD_LEFT, 6},
    };
    for (const auto& c : cases) {
        const unsigned long long bits = PadBits(c.held);
        Hold(c.button, true);
        Frame();
        CHECK(Input().held == c.held && Input().pressed == c.held && Input().released == 0);
        CHECK(Rec().held == bits && Rec().state == bits && Rec().heldOld == 0);
        CHECK(Rec().pressed == bits && Rec().released == 0);
        for (int i = 4; i < 16; i++) {
            CHECK(Rec().analog[i] == (i == c.pressure ? 0xFF : 0));
        }
        Frame();
        CHECK(Input().held == c.held && Input().pressed == 0 && Input().released == 0);
        CHECK(Rec().held == bits && Rec().heldOld == bits && Rec().pressed == 0 && Rec().released == 0);
        Hold(c.button, false);
        Frame();
        CHECK(Input().held == 0 && Input().pressed == 0 && Input().released == c.held);
        CHECK(Rec().held == 0 && Rec().pressed == 0 && Rec().released == bits);
        Frame();
        CHECK(Input().released == 0 && Rec().released == 0);
    }

    // One button's edges don't depend on another that stays held.
    Hold(SDL_GAMEPAD_BUTTON_NORTH, true);
    Frame();
    Hold(SDL_GAMEPAD_BUTTON_WEST, true);
    Frame();
    CHECK(Input().held == (HELD_TRIANGLE | HELD_SQUARE) && Input().pressed == HELD_SQUARE);
    Hold(SDL_GAMEPAD_BUTTON_NORTH, false);
    Frame();
    CHECK(Input().held == HELD_SQUARE && Input().pressed == 0 && Input().released == HELD_TRIANGLE);
    CHECK(Rec().released == PadBits(HELD_TRIANGLE));
    Hold(SDL_GAMEPAD_BUTTON_WEST, false);
    Frame();
}

static void TestTriggers() {
    Push(SDL_GAMEPAD_AXIS_LEFT_TRIGGER, 0xFF);
    Frame();
    CHECK(Input().held == HELD_L2 && Rec().pressed == PadBits(HELD_L2));
    CHECK(Input().pressShoulder[2] == 0xFF && Rec().analog[14] == 0xFF);
    // Letting go halfway changes the pressure but isn't a release.
    SDL_SetJoystickVirtualAxis(sGamepad, SDL_GAMEPAD_AXIS_LEFT_TRIGGER, 0);
    Frame();
    CHECK(Input().held == HELD_L2 && Rec().pressed == 0 && Rec().released == 0);
    CHECK(Rec().analog[14] >= 0x7F && Rec().analog[14] <= 0x80);
    ReleaseTriggers(sGamepad);
    Push(SDL_GAMEPAD_AXIS_RIGHT_TRIGGER, 0xFF);
    Frame();
    CHECK(Input().held == HELD_R2 && Rec().pressed == PadBits(HELD_R2) && Rec().released == PadBits(HELD_L2));
    CHECK(Rec().analog[14] == 0 && Rec().analog[15] == 0xFF);
    ReleaseTriggers(sGamepad);
    Frame();
}

static bool Left(int x, int y) {
    return Input().leftX == x && Input().leftY == y;
}

static void TestSticks() {
    // All the way in each direction. A centred stick sends 0x80, which is just off
    // the middle downwards, and that shows once the other direction is used.
    PushLeft(0x80, 0);
    CHECK(Left(0, 127) && Near(Input().angle, 0));
    CHECK(Rec().dir == 0x10 && Rec().dirNew == 0x10 && Rec().pressed == PadBits(HELD_LEFT_STICK_UP));
    CHECK(Rec().analog[2] == 0x7F && Rec().analog[3] == 0xFF); // the bytes themselves are inverted
    PushLeft(0x80, 0);
    CHECK(Rec().dir == 0x10 && Rec().dirNew == 0 && Rec().pressed == 0 && Rec().held == PadBits(HELD_LEFT_STICK_UP));
    PushLeft(0x80, 0xFF);
    CHECK(Left(0, -128) && Near(Input().angle, kPi));
    CHECK(Rec().dir == 0x20 && Rec().pressed == PadBits(HELD_LEFT_STICK_DOWN) &&
          Rec().released == PadBits(HELD_LEFT_STICK_UP));
    PushLeft(0, 0x80);
    CHECK(Left(-128, -1) && Near(Input().angle, 1.5786086f)); // a quarter turn and atan(1 / 128)
    CHECK(Rec().dir == 0x60 && Rec().held == PadBits(HELD_LEFT_STICK_LEFT));
    PushLeft(0xFF, 0x80);
    CHECK(Left(127, -1) && Near(Input().angle, -1.5786702f)); // and atan(1 / 127) the other way
    CHECK(Rec().dir == 0xA0 && Rec().held == PadBits(HELD_LEFT_STICK_RIGHT));
    CHECK(Rec().stickX == Input().angle);

    // Up to 63 from the middle is nothing. It takes more than 80 to be a direction.
    PushLeft(0xBF, 0x41);
    CHECK(Left(0, 0) && Rec().dir == 0 && Rec().held == 0);
    PushLeft(0xC0, 0x80);
    CHECK(Left(64, 0) && Rec().dir == 0x80 && Rec().held == 0);
    PushLeft(0xD0, 0x80);
    CHECK(Left(80, -1) && Rec().held == 0);
    PushLeft(0xD1, 0x80);
    CHECK(Left(81, -1) && Rec().held == PadBits(HELD_LEFT_STICK_RIGHT));
    PushLeft(0x40, 0x80);
    CHECK(Left(-64, 0) && Rec().dir == 0x40);

    // Past 64 in one direction, the other counts even when it's small.
    PushLeft(0xFF, 0x90);
    CHECK(Left(127, -17));
    PushLeft(0x90, 0);
    CHECK(Left(16, 127));
    PushLeft(0x80, 0x80);
    CHECK(Left(0, 0) && Rec().held == 0 && Rec().released == PadBits(HELD_LEFT_STICK_UP));

    PushRight(0xFF, 0x80);
    CHECK(Input().rightX == 127 && Input().rightY == -1);
    CHECK(Rec().dir == 0xA && Rec().held == PadBits(HELD_RIGHT_STICK_RIGHT));
    PushRight(0, 0x80);
    CHECK(Input().rightX == -128 && Rec().dir == 0x6 && Rec().held == PadBits(HELD_RIGHT_STICK_LEFT));
    PushRight(0x80, 0);
    CHECK(Input().rightX == 0 && Input().rightY == 127 && Rec().dir == 0x1 &&
          Rec().held == PadBits(HELD_RIGHT_STICK_UP));
    PushRight(0x80, 0xFF);
    CHECK(Input().rightY == -128 && Rec().dir == 0x2 && Rec().held == PadBits(HELD_RIGHT_STICK_DOWN));
    CHECK(Left(0, 0));
    PushRight(0x80, 0x80);

    // The left stick can work as the d-pad too, one frame later.
    PadInput* input = reinterpret_cast<PadInput*>(&D_007474A0);
    input->stickIsDpad = 1;
    PushLeft(0, 0);
    CHECK(input->held == (HELD_LEFT_STICK_LEFT | HELD_LEFT_STICK_UP));
    PushLeft(0xFF, 0xFF);
    CHECK((input->held & 0xF000) == (HELD_LEFT | HELD_UP));
    Frame();
    CHECK((input->held & 0xF000) == (HELD_RIGHT | HELD_DOWN));
    input->stickIsDpad = 0;
    PushLeft(0x80, 0x80);
}

// The stick's direction in the world depends on where the camera looks.
static void TestCamera() {
    static struct cCamera camera;
    std::memset(&camera, 0, sizeof(camera));
    camera.target.x = 1;
    D_005CAFF0 = &camera;
    PushLeft(0x80, 0);
    CHECK(Near(Input().angle, 0) && Near(Input().worldAngle, kPi / 2));
    PushLeft(0, 0x80);
    CHECK(Near(Input().worldAngle, 1.5786086f + kPi / 2 - 2 * kPi)); // stays within a half turn
    camera.eye.x = 1;
    camera.eye.z = 5;
    PushLeft(0x80, 0);
    CHECK(Near(std::fabs(Input().worldAngle), kPi));
    D_005CAFF0 = nullptr;
    PushLeft(0x80, 0);
    CHECK(Near(Input().worldAngle, 0));
    PushLeft(0x80, 0x80);
}

// The frames, counted from the press, in which a held button counts as pressed.
static std::vector<int> Repeats(int frames, bool soon) {
    std::vector<int> repeats;
    Hold(SDL_GAMEPAD_BUTTON_DPAD_DOWN, true);
    for (int i = 0; i < frames; i++) {
        Frame();
        const unsigned long long bits = soon ? Rec().setC : Rec().setB;
        if (bits == PadBits(HELD_DOWN)) {
            repeats.push_back(i);
        }
        CHECK(bits == 0 || bits == PadBits(HELD_DOWN));
    }
    Hold(SDL_GAMEPAD_BUTTON_DPAD_DOWN, false);
    Frame();
    CHECK(Rec().setB == 0 && Rec().setC == 0);
    return repeats;
}

static void TestRepeat() {
    CHECK((Repeats(18, false) == std::vector<int>{0, 11, 14, 17}));
    CHECK((Repeats(14, true) == std::vector<int>{0, 7, 10, 13}));
    D_007474A0.unk569 = 1; // 60 frames a second
    CHECK((Repeats(30, false) == std::vector<int>{0, 21, 26}));
    CHECK((Repeats(20, true) == std::vector<int>{0, 13, 18}));
    D_007474A0.unk569 = 2;
}

// Japanese has its own buttons to confirm and cancel.
static void TestLanguage() {
    const long long buttons[] = {D_003C3D38, D_003C3D40, D_003C3D48};
    D_007474A0.language = 0;
    Hold(SDL_GAMEPAD_BUTTON_SOUTH, true);
    Frame();
    CHECK(D_003C3D38 != buttons[0] && D_003C3D40 != buttons[1] && D_003C3D48 != buttons[2]);
    CHECK(Rec().held == PadBits(HELD_CROSS, true));
    D_007474A0.language = 1;
    Frame();
    CHECK(Rec().held == PadBits(HELD_CROSS));
    CHECK(D_003C3D38 == buttons[0] && D_003C3D40 == buttons[1] && D_003C3D48 == buttons[2]);
    Hold(SDL_GAMEPAD_BUTTON_SOUTH, false);
    Frame();
}

// A recording takes the place of the first pad until it ends.
static void TestRecording() {
    unsigned char recording[2][32] = {};
    std::memset(&recording[0][4], 0x80, 4);
    std::memset(&recording[1][4], 0x80, 4);
    recording[0][3] = 0x10;
    recording[1][2] = 0x08;
    D_00755840 = reinterpret_cast<char*>(recording);
    D_00755800 = 0;
    D_00755804 = 2;
    D_007474A0.flags5D8 |= 0x20;
    Frame();
    CHECK(Input().held == HELD_TRIANGLE);
    Frame();
    CHECK(Input().held == HELD_START && (D_007474A0.flags5D8 & 0x20) == 0);
    Frame();
    CHECK(Input().held == 0);
    D_00755840 = nullptr;
}

// Vibration runs for a number of frames, and stands still while the game does.
static void TestVibration() {
    unsigned char* slot = &D_005E8140[0x160];
    unsigned short wait = 3;
    slot[0] = 1;
    std::memcpy(&slot[4], &wait, 2);
    Frame();
    std::memcpy(&wait, &slot[4], 2);
    CHECK(wait == 2);
    D_007474A0.flags5D8 |= 0x4000000;
    Frame();
    std::memcpy(&wait, &slot[4], 2);
    CHECK(wait == 2);
    D_007474A0.flags5D8 &= ~0x4000000;
    for (int i = 0; i < 3; i++) {
        Frame();
    }
    CHECK(slot[0] == 0);
}

// The game reads the second pad but never uses it.
static void TestSecondPad() {
    SDL_Joystick* second = AttachGamepad();
    ReleaseTriggers(second);
    SDL_SetJoystickVirtualButton(second, SDL_GAMEPAD_BUTTON_SOUTH, true);
    for (int i = 0; i < 15; i++) {
        Frame();
    }
    CHECK(D_005E8140[0x482] == 0 && D_005E8140[0x483] == 0x40); // it did read it
    CHECK(Input(1).held == 0 && Input(1).leftX == 0 && Input().held == 0);
    Detach(second);

    // Unplugging the first one releases its buttons.
    Hold(SDL_GAMEPAD_BUTTON_SOUTH, true);
    Frame();
    CHECK(Input().held == HELD_CROSS);
    Detach(sGamepad);
    Frame();
    CHECK(Input().held == 0 && Input().released == HELD_CROSS);
}

int main(int, char**) {
    IgnoreRealGamepads();
    MakeFolder();
    Save("_DATA.AFS", MakeAfs({}));
    Save("GODHAND.FST", MakeListOf({}));
    Save("SLUS_215.03", MakeGameProgram());
    std::string error;
    CHECK(Copy::OpenGame(sFolder.string(), &error) && Game_LoadData());
    Copy::CloseGame();

    ChainYanker::RunHeadless();
    CHECK(ChainYanker::OpenWindow("Test") && ChainYanker::OpenInput());
    sGamepad = AttachGamepad();
    CHECK(sGamepad != nullptr);
    if (sGamepad == nullptr) {
        return 1;
    }
    ReleaseTriggers(sGamepad);
    D_007474A0.language = 1;
    D_007474A0.unk569 = 2;

    TestSetup();
    TestButtons();
    TestTriggers();
    TestSticks();
    TestCamera();
    TestRepeat();
    TestLanguage();
    TestRecording();
    TestVibration();
    TestSecondPad();
    ChainYanker::CloseInput();
    ChainYanker::CloseWindow();
    return Finish();
}
