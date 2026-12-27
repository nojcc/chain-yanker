// Checks the vibration that the game asks for, up to a gamepad's motors. Runs without a window. An SDL virtual gamepad
// stands in for a real one, and the expected values are worked out by hand.
#include <cstring>
#include <string>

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
#include "godhand/gameWork.h"

int scePadSetActAlign(int port, int slot, const unsigned char* align);
void func_0031A718(Pointer<void> pads);
void func_0031BB80(Pointer<void> pads);
}

static SDL_Joystick* sGamepad;
static Rumble sRumble;

static void Frame() {
    CHECK(Ps2Host::UpdateWindow());
    func_0031BB80(D_005E8140);
}

// Whether the gamepad's motors run like this, with the big one's strength up to 0xFF.
static bool MotorsAre(bool small, int big) {
    return sRumble.small == (small ? 0xFFFF : 0) && sRumble.big == big * 0x101;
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
    func_0031A718(D_005E8140);
    CHECK(Ps2Host::UpdateWindow());                          // this finds the gamepad
    CHECK(scePadSetActAlign(0, 0, &D_005E8140[0x158]) == 1); // which motor each byte is for

    TestVibration();
    TestMoments();
    TestSequences();
    Detach(sGamepad);
    Ps2Host::CloseInput();
    Ps2Host::CloseWindow();
    return Finish();
}
