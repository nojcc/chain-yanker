// Gives the sound driver orders for the sounds of a made-up bank, as the game's code does for each frame, and checks
// what the mixer makes of them. The sounds are flat, so a sample says how loud each side is.
#include <cstdlib>
#include <vector>

#include <SDL3/SDL_main.h>

#include "audio/mixer.h"
#include "bindings/sif.h"
#include "bindings/sound_driver.h"
#include "game_memory.h"
#include "made_up_bank.h"
#include "made_up_game.h"
#include "ps2host/audio.h"

extern "C" {
}

using namespace MadeUpBank;

static const int kSamples = 0x5000; // the address that the bank's samples go by

// The flags of an order, and one that only an answer has
enum { kUsed = 1, kStarted = 2, kStopped = 0x10, kCutOff = 0x20, kEnded = 0x80 };
enum { kBankSample = 1 };
constexpr int kFull = 0x3F80; // the loudest that the game uses, of 0x4000

static SoundVoiceOrder sOrders[64];
static SoundVoiceStatus sStatus[SOUND_VOICE_NUM];

struct Sides {
    int left, right;
};

// Runs a frame, and returns what plays in the middle of it.
static Sides RunFrame() {
    SoundDriver_Run(sOrders, sStatus);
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

// What each side should be, for an order at the loudest.
static bool IsNear(Sides played, double left, double right) {
    left = left * kFull / 0x4000;
    right = right * kFull / 0x4000;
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

static void Open(const std::vector<Sound>& sounds) {
    SoundDriver_Reset();
    std::fill(std::begin(sOrders), std::end(sOrders), SoundVoiceOrder{});
    Bytes table, samples;
    MakeSounds(sounds, &table, &samples);
    const int number = CopyBank(table, samples, kSamples);
    SoundDriver_SetBank(0, number, kSamples);
    CHECK(SoundDriver_CloseTable(number) == 0); // the driver has decoded it
    for (int i = 0; i < 3; i++) {
        CHECK(IsNear(RunFrame(), 0, 0));
    }
}

// Orders a voice to play one of the bank's sounds. Each order belongs to an effect with a number of its own.
static SoundVoiceOrder& Play(int voice, int sound, int left = kFull, int right = kFull, int pitch = 0) {
    static int sLast;
    SoundVoiceOrder& order = sOrders[voice];
    order = {};
    order.flags = kUsed | kStarted;
    order.kind = kBankSample;
    order.owner = ++sLast;
    order.sample = static_cast<unsigned short>(sound);
    order.pitch = static_cast<unsigned short>(pitch);
    order.left = static_cast<unsigned short>(left & 0x7FFF);
    order.right = static_cast<unsigned short>(right & 0x7FFF);
    return order;
}

static void Release(int voice) {
    sOrders[voice] = {};
    RunFrame();
}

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
    Open({{1, 1, true}});
    Play(0, 0);
    CHECK(IsNear(RunFrame(), 0x1000, 0x1000));
    // Its second entry has the first one's sound, the third is empty, and the last one's sound isn't there.
    Bytes table, samples;
    MakeSounds({{2, 1, true}}, &table, &samples);
    table.resize(4 * 16);
    std::copy_n(table.begin(), 16, table.begin() + 16);
    std::copy_n(table.begin(), 16, table.begin() + 48);
    Put(&table, 48, static_cast<uint32_t>(samples.size()), 4);
    const int other = kSamples + 0x100, number = CopyBank(table, samples, other);
    SoundDriver_SetBank(0, number, other);
    CHECK(IsNear(RunFrame(), 0x1000, 0x1000)); // the voice still has its sound
    sOrders[0].flags |= kCutOff | kStopped;
    RunFrame();
    Release(0);
    // The game can set it again. Without a table or samples, the bank stays as it is.
    SoundDriver_SetBank(0, number, other);
    SoundDriver_SetBank(0, number + 1, other);
    SoundDriver_SetBank(0, number, kSamples);
    SoundDriver_SetBank(SOUND_BANK_NUM, number, other);
    CHECK(SoundDriver_CloseTable(number) == 0);
    for (int i = 0; i < 4; i++) {
        Play(0, i);
        CHECK(IsNear(RunFrame(), i < 2 ? 0x2000 : 0, i < 2 ? 0x2000 : 0));
        CHECK(((sStatus[0].flags & kEnded) != 0) == (i >= 2)); // what it can't play ends at once
        sOrders[0].flags |= kCutOff | kStopped;
        RunFrame();
        Release(0);
    }
}

// A sound plays until it ends, and the driver says so.
static void TestEnd() {
    Open({{4, 120}, {-3, 60, false, 24000}});
    const int owner = Play(0, 0).owner;
    // 120 blocks of 28 samples last 2.2 frames of 1,536.
    CHECK(IsNear(RunFrame(), 0x4000, 0x4000));
    CHECK(sStatus[0].owner == owner && (sStatus[0].flags & (kUsed | kStarted | kEnded)) == (kUsed | kStarted));
    CHECK(IsNear(RunFrame(), 0x4000, 0x4000));
    CHECK(IsNear(RunFrame(), 0, 0));
    RunFrame();
    CHECK(sStatus[0].owner == owner && (sStatus[0].flags & kEnded));
    Release(0);
    CHECK(sStatus[0].flags == 0 && sStatus[0].owner == 0);
    // At half the rate, 60 blocks last as long.
    Play(1, 1);
    CHECK(IsNear(RunFrame(), -0x3000, -0x3000) && IsNear(RunFrame(), -0x3000, -0x3000) && IsNear(RunFrame(), 0, 0));
}

static void TestVolume() {
    Open({{4, 1, true}});
    SoundVoiceOrder& order = Play(0, 0, kFull / 2, kFull / 4);
    CHECK(IsNear(RunFrame(), 0x2000, 0x1000));
    order.left = 0;                                                // a change while it plays
    order.right = static_cast<unsigned short>(-kFull / 2 & 0x7FFF); // turned around
    CHECK(IsNear(RunFrame(), 0, -0x2000));
    Play(1, 0, kFull, kFull); // both at once
    CHECK(IsNear(RunFrame(), 0x4000, 0x2000));
}

static void TestStop() {
    Open({{4, 1, true}});
    SoundVoiceOrder& order = Play(0, 0);
    CHECK(IsNear(RunFrame(), 0x4000, 0x4000));
    order.flags |= kStopped; // as its envelope says, which is at once
    CHECK(IsNear(RunFrame(), 0, 0));
    RunFrame();
    CHECK(sStatus[0].flags & kEnded);
    Play(0, 0); // another effect on the same voice
    CHECK(IsNear(RunFrame(), 0x4000, 0x4000));
    SoundDriver_Reset();
    sOrders[0] = {};
    CHECK(IsNear(RunFrame(), 0, 0) && sStatus[0].flags == 0);
}

// The pitch, from how long 240 blocks last: 4.4 frames at their own.
static void TestPitch() {
    Open({{4, 240}});
    const int octave = 12 * 128;
    const int wanted[][2] = {{0, 5}, {octave, 2}, {-octave, 9}, {octave / 2, 3}}; // a frame's middle is 1/3 into it
    for (const auto& [pitch, frames] : wanted) {
        Play(0, 0, kFull, kFull, pitch);
        int count = 0;
        while (RunFrame().left != 0) {
            count++;
        }
        CHECK(count == frames);
        Release(0);
    }
}

int main(int, char**) {
    if (!StartPs2()) {
        return 1;
    }
    TestTables();
    TestBanks();
    TestEnd();
    TestVolume();
    TestStop();
    TestPitch();
    return Finish();
}
