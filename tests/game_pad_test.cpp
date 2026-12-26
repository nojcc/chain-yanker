// Checks the game's pad state, from a gamepad's input to what the game reads. Runs
// without a window. An SDL virtual gamepad stands in for a real one, and the
// expected values are worked out by hand.
#include <cmath>
#include <cstring>
#include <vector>

#include <SDL3/SDL.h>
#include <SDL3/SDL_main.h>

#include "game_memory.h"
#include "made_up_game.h"
#include "ps2host/input.h"
#include "ps2host/video.h"
#include "copy/copy.h"
#include "virtual_gamepad.h"

extern "C" {
#include "game/data.h"
#include "game/pad.h"
#include "game/vibration.h"
#include "godhand/PadRec.h"
#include "godhand/cCamera.h"
#include "godhand/gameWork.h"

void func_0031A718(Pointer<void> pads);
}

static Pointer<cCamera>& D_005CAFF0 = At<Pointer<cCamera>>(0x005CAFF0);
static int &D_00755800 = At<int>(0x00755800), &D_00755804 = At<int>(0x00755804);
static Pointer<char>& D_00755840 = At<Pointer<char>>(0x00755840);
static const long long &D_003C3D38 = At<long long>(0x003C3D38), &D_003C3D40 = At<long long>(0x003C3D40),
                       &D_003C3D48 = At<long long>(0x003C3D48);

static const float kPi = 3.1415927f;

static SDL_Joystick* sGamepad;
static Rumble sRumble;

// The game work starts with both pads' input, then has the first one's record.
static const PadInput& Input(int pad = 0) {
    return reinterpret_cast<const PadInput*>(&D_007474A0)[pad];
}

static const PadRec& Rec() {
    return *reinterpret_cast<const PadRec*>(reinterpret_cast<const char*>(&D_007474A0) + 0x178);
}

static void Frame() {
    CHECK(Ps2Host::UpdateWindow());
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

// Whether the gamepad's motors run like this, with the big one's strength up to 0xFF.
static bool MotorsAre(bool small, int big) {
    return sRumble.small == (small ? 0xFFFF : 0) && sRumble.big == big * 0x101;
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
    cCamera& camera = *Make<cCamera>();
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
    unsigned char (&recording)[2][32] = *Make<unsigned char[2][32]>();
    std::memset(&recording[0][4], 0x80, 4);
    std::memset(&recording[1][4], 0x80, 4);
    recording[0][3] = 0x10;
    recording[1][2] = 0x08;
    D_00755840 = reinterpret_cast<char*>(&recording);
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

// A moment of vibration waits for a frame, and the gamepad gets what a frame asks for
// at the start of the next one.
static void TestMoments() {
    const struct {
        unsigned int way;
        int big;
        int frames;
    } cases[] = {{0, 0xFF, 4}, {1, 0xFF, 6}, {2, 0xFF, 10}, {3, 0xFF, 14}, {4, 0x28, 2}, {5, 0xFF, 4}};
    for (int shift = 0; shift < 2; shift++) {
        D_007474A0.frameShift = shift; // at 60 frames a second it takes twice as many
        for (const auto& c : cases) {
            func_0012C348(0, c.way);
            Frame();
            Frame();
            CHECK(MotorsAre(false, 0));
            for (int i = 0; i < c.frames << shift; i++) {
                Frame();
                CHECK(MotorsAre(true, c.big));
            }
            Frame();
            CHECK(MotorsAre(false, 0));
        }
    }
    D_007474A0.frameShift = 0;

    // The motors stop while the game stands still, and go on after it.
    func_0012C348(0, 0);
    for (int i = 0; i < 3; i++) {
        Frame();
    }
    CHECK(MotorsAre(true, 0xFF));
    D_007474A0.flags5D8 |= 0x4000000;
    Frame();
    Frame();
    CHECK(MotorsAre(false, 0));
    D_007474A0.flags5D8 &= ~0x4000000;
    Frame();
    Frame();
    CHECK(MotorsAre(true, 0xFF));

    // The flag that turns vibration off ends it and doesn't let another one start.
    D_00747A2C.unk00 |= 0x8000000;
    Frame();
    func_0012C348(0, 0);
    Frame();
    CHECK(MotorsAre(false, 0));
    D_00747A2C.unk00 &= ~0x8000000;
    for (int i = 0; i < 4; i++) {
        Frame();
        CHECK(MotorsAre(false, 0));
    }
}

// The system file has the place of a table with two sequences. The first has one
// point, for the small motor. The second has two for each: the big one goes from 0x40
// to 0xC0 in 4 frames, and the small one from 0xFF to 0.
static const struct SystemFile {
    unsigned int unused, table;
    unsigned short count, unused2;
    struct {
        unsigned char big, small;
        unsigned short first;
    } sequences[2];
    struct {
        unsigned char strength, unused;
        unsigned short frame;
    } points[5];
} sSystemFile = {0, 8, 2, 0, {{0, 1, 0}, {2, 2, 1}}, {{1, 0, 0}, {0x40, 0, 0}, {0xC0, 0, 4}, {0xFF, 0, 0}, {0, 0, 4}}};

static void PlaySequence(int number, int flags) {
    cPadVib_setSeq(&D_005E80E0, number, flags, 1.0f);
    for (int i = 0; i < 2; i++) {
        func_002BDBD0(&D_005E80E0);
        Frame();
    }
}

// The small motor can only be on or off, so its strength adds up, and it runs for a
// frame whenever that comes to 0xFF.
static void TestSequences() {
    func_002BDBD0(&D_005E80E0); // there's no table yet
    SystemFile* const file = Make<SystemFile>();
    *file = sSystemFile;
    D_007474A0.sysData = reinterpret_cast<char*>(file);
    cPadVib_init(&D_005E80E0);
    CHECK(D_005E80E0.table == reinterpret_cast<unsigned char*>(&file->count) && D_005E80E0.motor == nullptr);
    func_002BDBD0(&D_005E80E0); // nothing plays yet
    Frame();
    CHECK(MotorsAre(false, 0));

    const struct {
        bool small;
        int big;
    } once[] = {{true, 0x40}, {false, 0x60}, {true, 0x80}, {false, 0xA0}, {false, 0}, {false, 0}},
      again[] = {{true, 0x40}, {false, 0x60}, {true, 0x80}, {true, 0x40}, {false, 0x60}, {true, 0x80}, {true, 0x40}};
    PlaySequence(1, 0);
    for (const auto& motors : once) {
        func_002BDBD0(&D_005E80E0);
        Frame();
        CHECK(MotorsAre(motors.small, motors.big));
    }
    CHECK(D_005E80E0.motor == nullptr);

    PlaySequence(1, 1);
    for (const auto& motors : again) {
        func_002BDBD0(&D_005E80E0);
        Frame();
        CHECK(MotorsAre(motors.small, motors.big));
    }
    cPadVib_stopSeq(&D_005E80E0);
    for (int i = 0; i < 3; i++) {
        func_002BDBD0(&D_005E80E0);
        Frame();
    }
    CHECK(MotorsAre(false, 0));

    // One point at the start is over after a frame.
    PlaySequence(0, 0);
    CHECK(D_005E80E0.motor == nullptr && D_005E80E0.accum == 1);
    D_007474A0.sysData = nullptr;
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
    if (!StartPs2()) {
        return 1;
    }
    IgnoreRealGamepads();
    MakeFolder();
    Save("_DATA.AFS", MakeAfs({}));
    Save("GODHAND.FST", MakeListOf({}));
    Save("SLUS_215.03", MakeGameProgram());
    std::string error;
    CHECK(Copy::OpenGame(sFolder.string(), &error) && Game_LoadData());
    Copy::CloseGame();

    Ps2Host::RunHeadless();
    CHECK(Ps2Host::OpenWindow("Test") && Ps2Host::OpenInput());
    sGamepad = AttachGamepad(&sRumble);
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
    TestMoments();
    TestSequences();
    TestSecondPad();
    Ps2Host::CloseInput();
    Ps2Host::CloseWindow();
    return Finish();
}
