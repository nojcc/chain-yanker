// Plays the effects of a made-up bank through the sound driver, and checks what the mixer
// makes of them. The sounds are flat, so a sample says how loud each side is.
#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <cstring>
#include <set>

#include <SDL3/SDL_main.h>

#include "audio/mixer.h"
#include "game_memory.h"
#include "bindings/sde.h"
#include "bindings/sif.h"
#include "bindings/sound_driver.h"
#include "made_up_bank.h"
#include "made_up_game.h"
#include "ps2host/audio.h"

extern "C" {
#include "bindings/sde_internal.h"
#include "godhand/SndEntry.h"
#include "godhand/sndTiming.h"
}

using namespace MadeUpBank;

static const int kSamples = 0x5000; // the address that the bank's samples go by

struct Sides {
    int left, right;
};

// Runs a frame, and returns what plays in the middle of it.
static Sides RunFrame() {
    func_00375380();
    func_00375500();
    Sides middle = {};
    for (int block = 0; block < 6; block++) {
        short samples[Ps2Host::kSoundBlockLength * 2] = {};
        Ps2Host::MixSound(samples);
        if (block == 2) {
            middle = {samples[0], samples[1]};
        }
    }
    return middle;
}

static bool IsNear(Sides played, double left, double right) {
    if (std::abs(played.left - left) > 3 || std::abs(played.right - right) > 3) {
        std::fprintf(stderr, "%d, %d isn't near %f, %f\n", played.left, played.right, left, right);
        return false;
    }
    return true;
}

// Copies a bank to the driver, and returns its table's number.
static int CopyBank(const Bytes& table, const Bytes& samples, int address) {
    const int size = static_cast<int>(table.size()), number = SoundDriver_OpenTable(size);
    CHECK(number != 0 && SoundDriver_WriteTable(number, table.data(), size) == 1);
    SoundDriver_WriteSamples(address, samples.data(), static_cast<int>(samples.size()));
    return number;
}

static void Open(const std::vector<Effect>& effects, const std::vector<Sound>& sounds,
                 const Curve& loudness = {{0, 0x7F}}, const Curve& other = {}) {
    sndDrv_start();
    SdeSystemOutModeSet(1);
    Local<SndSystemVol> volumes;
    *volumes = {{0x7F, 0x7F}, 0, {0x7F, 0x7F, 0x7F, 0x7F, 0x7F}};
    SdeSystemVolSet(volumes.Get());
    Bytes table, samples;
    MakeSounds(sounds, &table, &samples);
    const Bytes contents = MakeList(effects, loudness, other);
    unsigned char* const list = Make<unsigned char>(contents.size());
    std::copy(contents.begin(), contents.end(), list);
    const int number = CopyBank(table, samples, kSamples);
    func_00374B70(0, list, number, kSamples, nullptr);
    CHECK(SoundDriver_CloseTable(number) == 0); // the driver has decoded it
    for (int i = 0; i < 3; i++) {
        CHECK(IsNear(RunFrame(), 0, 0));
    }
}

static void GetEffect(int number, SndEntryParam* effect) {
    CHECK(SdeIssTblGet(0, static_cast<short>(number), effect) == 0);
}

// The angle is in degrees, and only matters in surround sound.
static int Play(int number, int angle = 0) {
    Local<SndEntryParam> effect;
    GetEffect(number, effect.Get());
    effect->pan = static_cast<short>(angle);
    const int id = BuildSoundNode_374DF8(effect.Get(), 0);
    CHECK(id != 0);
    return id;
}

static const double kFull = 0x3F80 / double(0x4000); // the game's loudest

// What the game gets for a table instead of memory.
static void TestTables() {
    void *first = sceSifAllocIopHeap(16), *second = sceSifAllocIopHeap(16);
    CHECK(first != nullptr && second != nullptr && first != second);
    CHECK(sceSifAllocIopHeap(0) == nullptr && sceSifAllocIopHeap(-16) == nullptr);
    const int number = static_cast<int>(AddressOf(first));
    const unsigned char table[17] = {};
    CHECK(SoundDriver_WriteTable(number, table, 16) == 1 && SoundDriver_WriteTable(number, table, 17) == 0);
    CHECK(Tramp_sceSifFreeSysMemory_3B5A50(first) == 0 && Tramp_sceSifFreeSysMemory_3B5A50(first) == -1);
    CHECK(SoundDriver_WriteTable(number, table, 16) == 0);
    CHECK(Tramp_sceSifFreeSysMemory_3B5A50(second) == 0);
}

// Another bank takes the place of one whose sound still plays.
static void TestBanks() {
    Open({{0, 0, 0}, {1, 1, 1}, {2, 2, 2}, {3, 3, 3}}, {{1, 1, true}});
    const int first = Play(0);
    CHECK(IsNear(RunFrame(), 0x1000 * kFull, 0x1000 * kFull));
    // Its second entry has the first one's sound, the third is empty, and the last one's sound isn't there.
    Bytes table, samples;
    MakeSounds({{2, 1, true}}, &table, &samples);
    table.resize(4 * 16);
    std::copy_n(table.begin(), 16, table.begin() + 16);
    std::copy_n(table.begin(), 16, table.begin() + 48);
    Put(&table, 48, static_cast<uint32_t>(samples.size()), 4);
    const int other = kSamples + 0x100, number = CopyBank(table, samples, other);
    SoundDriver_SetBank(0, number, other);
    CHECK(IsNear(RunFrame(), 0x1000 * kFull, 0x1000 * kFull)); // the voice still has its sound
    func_00375050(first, 0);
    RunFrame();
    // The game can set it again. Without a table or samples, the bank stays as it is.
    SoundDriver_SetBank(0, number, other);
    SoundDriver_SetBank(0, number + 1, other);
    SoundDriver_SetBank(0, number, kSamples);
    SoundDriver_SetBank(SOUND_BANK_NUM, number, other);
    CHECK(SoundDriver_CloseTable(number) == 0);
    for (int i = 0; i < 4; i++) {
        const int id = Play(i);
        CHECK(IsNear(RunFrame(), i < 2 ? 0x2000 * kFull : 0, i < 2 ? 0x2000 * kFull : 0));
        func_00375050(id, 0);
        RunFrame();
    }
}

// An effect plays until its sound ends, and then the driver forgets it.
static void TestPlay() {
    Open({{0, 0, 0}, {1, 1, 1}}, {{4, 120}, {-3, 60, false, 24000}});
    CHECK(SdeIssEndCheck() == 0);
    const int id = Play(0);
    CHECK(SdeIssStatusGetBySndId(id) == 1 && SdeIssEndCheck() == 1); // asked for
    // 120 blocks of 28 samples last 2.2 frames of 1,536.
    CHECK(IsNear(RunFrame(), 0x4000 * kFull, 0x4000 * kFull));
    CHECK(SdeIssStatusGetBySndId(id) == 2 && func_00375128(0) != 0); // playing
    CHECK(IsNear(RunFrame(), 0x4000 * kFull, 0x4000 * kFull));
    CHECK(IsNear(RunFrame(), 0, 0));
    CHECK(IsNear(RunFrame(), 0, 0)); // the answer that it ended comes a frame later
    RunFrame();
    CHECK(SdeIssStatusGetBySndId(id) == 0 && SdeIssEndCheck() == 0);
    // At half the rate, 60 blocks last as long.
    Play(1);
    CHECK(IsNear(RunFrame(), -0x3000 * kFull, -0x3000 * kFull));
    CHECK(IsNear(RunFrame(), -0x3000 * kFull, -0x3000 * kFull));
    CHECK(IsNear(RunFrame(), 0, 0));
    // One that the bank doesn't have.
    Local<SndEntryParam> none;
    CHECK(SdeIssTblGet(0, 2, none.Get()) == -1 && BuildSoundNode_374DF8(none.Get(), 0) == 0);
}

static void TestVolume() {
    Open({{0, 0, 0, 0, 0, 0x40}, {0, 1, 1, 0, 0, 0x7F, 0x20}, {0, 2, 2, 0, 0, 0x7F, 0x7F}}, {{4, 1, true}});
    int id = Play(0);
    // 64 of 127
    CHECK(IsNear(RunFrame(), 0x4000 * kFull * 64 / 127, 0x4000 * kFull * 64 / 127));
    func_00375050(id, 0);
    RunFrame();
    id = Play(1); // half to the left: the right side is at 0x20 of 0x40
    const Sides left = RunFrame();
    CHECK(IsNear(left, 0x4000 * kFull, 0x4000 * kFull / 2));
    // A change while it plays
    Local<SndEntryParam> effect;
    GetEffect(1, effect.Get());
    effect->dirty = 1;
    effect->volL = 0x20;
    CHECK(AddSoundEntry_374F30(id, effect.Get()) == 0);
    CHECK(IsNear(RunFrame(), 0x4000 * kFull * 32 / 127, 0x4000 * kFull * 32 / 127 / 2));
    // The game's volume for effects
    Local<SndSystemVol> volumes;
    *volumes = {{0x7F, 0x40}, 0, {0x7F, 0x7F, 0x7F, 0x7F, 0x7F}};
    SdeSystemVolSet(volumes.Get());
    SdePlayVolReset(1);
    CHECK(IsNear(RunFrame(), 0x4000 * kFull * 32 / 127 * 64 / 127, 0x4000 * kFull * 32 / 127 * 64 / 127 / 2));
    func_00375050(id, 0);
    RunFrame();
    volumes->master[1] = 0x7F;
    SdeSystemVolSet(volumes.Get());
    // All the way to the right, and then in mono
    id = Play(2);
    CHECK(IsNear(RunFrame(), 0, 0x4000 * kFull));
    func_00375050(id, 0);
    RunFrame();
    SdeSystemOutModeSet(0);
    Play(2);
    CHECK(IsNear(RunFrame(), 0x4000 * kFull, 0x4000 * kFull));
}

// In surround sound a table in the game's program says how loud each side is for each degree. A second turn reads it
// from the other end, and turns the right side around.
static void TestSurround() {
    auto& sides = At<float[361][2]>(0x0045A610);
    sides[90][0] = 0.5f;
    sides[90][1] = 0.25f;
    sides[270][0] = 0.75f;
    sides[270][1] = 0.125f;
    Open({{0, 0, 0}}, {{4, 1, true}});
    SdeSystemOutModeSet(2);
    const int id = Play(0, 90);
    CHECK(IsNear(RunFrame(), 0x4000 * kFull / 2, 0x4000 * kFull / 4));
    func_00375050(id, 0);
    RunFrame();
    Play(0, 360 + 90);
    CHECK(IsNear(RunFrame(), 0x4000 * kFull * 3 / 4, -0x4000 * kFull / 8));
}

static void TestStop() {
    Open({{0, 0, 3}}, {{4, 1, true}});
    int id = Play(0);
    RunFrame();
    func_00375050(id, 0); // at once
    CHECK(IsNear(RunFrame(), 0, 0));
    RunFrame();
    CHECK(SdeIssStatusGetBySndId(id) == 0);
    // A fade over 10 frames
    id = Play(0);
    RunFrame();
    RunFrame();
    func_00375050(id, 10);
    int last = 0x4000;
    int frames = 0;
    for (Sides played = RunFrame(); played.left > 0 && frames < 60; played = RunFrame(), frames++) {
        CHECK(played.left < last);
        last = played.left;
    }
    CHECK(frames >= 8 && frames <= 11);
    // All of them
    Play(0);
    Play(0);
    CHECK(IsNear(RunFrame(), 0x8000 * kFull, 0x8000 * kFull)); // both
    func_00375050(0, 0);
    CHECK(IsNear(RunFrame(), 0, 0));
    RunFrame();
    RunFrame();
    CHECK(SdeIssEndCheck() == 0);
}

// Effects take turns on the voices they may use.
static void TestPriority() {
    Open({{0, 4, 5, 5}, {1, 4, 5, 4}, {1, 4, 5, 5}, {1, 4, 5, 5, 0x20}, {2, 4, 5, 6}},
         {{1, 1, true}, {2, 1, true}, {4, 1, true}});
    const int first = Play(0), second = Play(0);
    CHECK(IsNear(RunFrame(), 0x2000 * kFull, 0x2000 * kFull));
    RunFrame();
    const int lower = Play(1), equal = Play(2);
    CHECK(IsNear(RunFrame(), 0x2000 * kFull, 0x2000 * kFull));
    CHECK(SdeIssStatusGetBySndId(lower) == 0 && SdeIssStatusGetBySndId(equal) == 0);
    // This may end one that is as important, and this one is more important.
    const int replacing = Play(3);
    CHECK(IsNear(RunFrame(), 0x3000 * kFull, 0x3000 * kFull));
    CHECK(SdeIssStatusGetBySndId(replacing) == 2);
    CHECK((SdeIssStatusGetBySndId(first) != 0) + (SdeIssStatusGetBySndId(second) != 0) == 1);
    Play(4);
    CHECK(IsNear(RunFrame(), 0x6000 * kFull, 0x6000 * kFull));
}

// The pitch, from how long 240 blocks last: 4.4 frames at their own.
static void TestPitch() {
    Open({{0, 0, 0},
          {0, 0, 0, 0, 0, 0x7F, 0x40, 0, 0, 12 * 128},
          {0, 0, 0, 0, 0, 0x7F, 0x40, -12 * 128, -12 * 128},
          {0, 0, 0, 0, 0, 0x7F, 0x40, 0, 0, 6 * 128}},
         {{4, 240}});
    const int frames[] = {5, 2, 9, 3}; // the middle of a frame is 1/3 into it
    for (int i = 0; i < 4; i++) {
        Play(i);
        int count = 0;
        while (RunFrame().left != 0) {
            count++;
        }
        CHECK(count == frames[i]);
        RunFrame();
    }
    // Random numbers are from 0 to 255, and a range includes both ends.
    std::set<int> values, pitches;
    Local<SeqRange> range;
    *range = {};
    range->min = -3;
    range->max = 5;
    for (int i = 0; i < 5000; i++) {
        values.insert(func_00377FA0());
        pitches.insert(SdeVregRndPchGet(range.Get()));
    }
    CHECK(values.size() > 100 && *values.begin() >= 0 && *values.rbegin() <= 255);
    CHECK(*pitches.begin() == -3 && *pitches.rbegin() == 5 && pitches.size() == 9);
}

// An effect gets quieter with the distance.
static void TestDistance() {
    Open({{0, 0, 0}}, {{4, 1, true}}, {{10, 100}, {20, 60}, {40, 0}}, {{0, 5}, {100, 25}});
    Local<SndEntryParam> effect;
    GetEffect(0, effect.Get());
    Local<unsigned short> value;
    const int wanted[][2] = {{0, 100}, {10, 100}, {15, 80}, {20, 60}, {25, 45}, {40, 0}, {1000, 0}};
    for (const auto& [distance, loudness] : wanted) {
        CHECK(func_003781F8(static_cast<short>(distance), effect.Get(), value.Get()) == 0 && *value == loudness);
    }
    CHECK(func_003781F8(-1, effect.Get(), value.Get()) == -1 && *value == 0);
    // The PS2 cuts off 20 / 100, so 50 times that is just under 10, and 15 times that just under 3.
    CHECK(func_00378398(50, effect.Get(), value.Get()) == 0 && *value == 5 + 9);
    CHECK(UpdateEntryVolume_3751B8(effect.Get(), 15) == 0 && effect->volL == 127 * 80 / 127 && effect->unk1C == 5 + 2);
    GetEffect(0, effect.Get());
    effect->unk0E = 1; // it's as loud from everywhere
    CHECK(UpdateEntryVolume_3751B8(effect.Get(), 15) == 0 && effect->volL == 127);
    CHECK(UpdateEntryParams_3752A0(effect.Get(), 90) == 0 && effect->pitch == 64 && effect->pan == 90);
}

// What the port can't play ends at once, and takes no voice.
static void TestMissing() {
    Open({{1000, 0, 0}, {-1, 0, 0}, {0, 0, 0, 0, 0, 0x7F, 0x40, 0, 0, 0, 0, {}, 3}, {0, 0, 0}}, {{4, 1, true}});
    for (int i = 0; i < 3; i++) {
        const int id = Play(i);
        for (int j = 0; j < 3; j++) {
            CHECK(IsNear(RunFrame(), 0, 0));
        }
        CHECK(SdeIssStatusGetBySndId(id) == 0 && SdeIssEndCheck() == 0);
    }
    Play(3);
    CHECK(IsNear(RunFrame(), 0x4000 * kFull, 0x4000 * kFull));
}

int main(int, char**) {
    if (!StartPs2()) {
        return 1;
    }
    At<unsigned>(0x003F2814) = 0x0037D310; // the function that finds a voice, from a table in the game's program
    TestTables();
    TestBanks();
    TestPlay();
    TestVolume();
    TestSurround();
    TestStop();
    TestPriority();
    TestPitch();
    TestDistance();
    TestMissing();
    return Finish();
}
