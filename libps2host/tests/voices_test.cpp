#include "ps2host/audio.h"

#include <cmath>
#include <cstdlib>
#include <vector>

#include "audio/mixer.h"
#include "test.h"

using namespace Ps2Host;

// The two bytes that start a block, and its flags.
const int kEnd = 1, kRepeat = 3, kRepeated = 4;
// An envelope that is at its loudest at once, stays there, and goes silent at once.
const int kFlat = 0x00FF, kFlatRelease = 0x5FC0;
const int kPitchOne = 0x1000;

using Bytes = std::vector<unsigned char>;

// Adds a block of 28 equal samples: level is from -8 to 7, each 0x1000 >> shift.
static void AddFlat(Bytes& sound, int level, int flags, int filterAndShift = 0) {
    sound.push_back(static_cast<unsigned char>(filterAndShift));
    sound.push_back(static_cast<unsigned char>(flags));
    sound.insert(sound.end(), 14, static_cast<unsigned char>((level & 15) * 0x11));
}

static void Start(int voice, const Bytes& sound, int pitch = kPitchOne, int address = 0x100) {
    CHECK(WriteSoundMemory(address, sound.data(), static_cast<int>(sound.size())));
    SetVoicePitch(voice, pitch);
    SetVoiceEnvelope(voice, kFlat, kFlatRelease);
    SetVoiceVolume(voice, 0x3FFF, 0x3FFF);
    StartVoice(voice, address);
}

// What the left or the right side plays next.
static std::vector<int> Play(int blocks, int side = 0) {
    std::vector<int> played;
    for (int block = 0; block < blocks; block++) {
        short samples[kSoundBlockLength * 2] = {};
        MixSound(samples);
        for (int i = 0; i < kSoundBlockLength; i++) {
            played.push_back(samples[i * 2 + side]);
        }
    }
    return played;
}

static bool IsNear(int value, double wanted, double most = 2) {
    if (std::abs(value - wanted) > most) {
        std::fprintf(stderr, "%d isn't near %f\n", value, wanted);
        return false;
    }
    return true;
}

static void TestMemory() {
    const unsigned char bytes[16] = {};
    CHECK(WriteSoundMemory(0, bytes, 16) && WriteSoundMemory(kSoundMemorySize - 16, bytes, 16));
    CHECK(WriteSoundMemory(kSoundMemorySize, bytes, 0));
    CHECK(!WriteSoundMemory(kSoundMemorySize - 15, bytes, 16));
    CHECK(!WriteSoundMemory(-1, bytes, 16) && !WriteSoundMemory(0, bytes, -1));
    // There are no such voices.
    StartVoice(-1, 0);
    StartVoice(kVoiceCount, 0);
    CHECK(!IsVoicePlaying(-1) && !IsVoicePlaying(kVoiceCount) && !IsVoicePlaying(0));
}

// Three blocks at different levels. The last repeats from the second.
static void TestRepeat() {
    Bytes sound;
    AddFlat(sound, 1, 0);
    AddFlat(sound, 2, kRepeated);
    AddFlat(sound, -3, kRepeat);
    Start(5, sound);
    const std::vector<int> played = Play(2);
    for (int block = 0; block < 18; block++) {
        const int level = block == 0 ? 0x1000 : block % 2 ? 0x2000 : -0x3000;
        CHECK(IsNear(played[static_cast<size_t>(block * 28 + 15)], level));
    }
    CHECK(IsVoicePlaying(5));
    StopVoice(5);
    Play(1);
    CHECK(!IsVoicePlaying(5));
    CHECK(Play(1)[0] == 0);
}

static void TestEnd() {
    Bytes sound;
    AddFlat(sound, 4, 0);
    AddFlat(sound, 4, kEnd);
    AddFlat(sound, 7, kRepeat);
    Start(0, sound);
    CHECK(IsVoicePlaying(0));
    const std::vector<int> played = Play(1);
    CHECK(IsNear(played[50], 0x4000) && played[60] == 0 && played[255] == 0);
    CHECK(!IsVoicePlaying(0));
    // One that is stopped before it was heard ends at once.
    StartVoice(0, 0x100);
    StopVoice(0);
    CHECK(!IsVoicePlaying(0));
}

// A square wave of 28 samples, at three pitches.
static void TestPitch() {
    Bytes sound = {0, kRepeat | kRepeated};
    sound.insert(sound.end(), 7, 0x44);
    sound.insert(sound.end(), 7, 0xCC);
    for (const int pitch : {0x800, 0x1000, 0x2000, 0x9999}) {
        Start(47, sound, pitch);
        const std::vector<int> played = Play(28);
        int rises = 0;
        for (size_t i = 1; i < played.size(); i++) {
            rises += played[i - 1] < 0 && played[i] >= 0;
        }
        CHECK(IsNear(rises, 256.0 * (pitch == 0x9999 ? 0x3FFF : pitch) / 0x1000, 1));
        StopVoice(47);
        Play(1);
    }
}

// Each filter adds a part of the last two samples.
static void TestFilters() {
    const int filters[5][2] = {{0, 0}, {60, 0}, {115, -52}, {98, -55}, {122, -60}};
    for (int filter = 0; filter < 5; filter++) {
        Bytes sound = {static_cast<unsigned char>(filter << 4 | 2), kEnd, 0x05};
        sound.insert(sound.end(), 13, 0);
        double samples[31] = {0, 0, 5 * 0x400};
        for (int i = 3; i < 30; i++) {
            samples[i] = (samples[i - 1] * filters[filter][0] + samples[i - 2] * filters[filter][1]) / 64;
        }
        Start(1, sound);
        const std::vector<int> played = Play(1);
        // With no place between two samples, a sample has a weight of exp(0), its neighbours exp(-1 / 0.634), and the
        // next but one exp(-4 / 0.634), of their sum.
        for (int i = 3; i < 25; i++) {
            const double sum =
                samples[i] * 0.7068 + (samples[i - 1] + samples[i + 1]) * 0.1460 + samples[i + 2] * 0.0013;
            CHECK(IsNear(played[static_cast<size_t>(i + 1)], sum, 25));
        }
    }
    // A shift above 12 is the same as 9.
    Bytes sound;
    AddFlat(sound, 7, kEnd, 13);
    Start(1, sound);
    CHECK(IsNear(Play(1)[14], 7 * 8, 1));
}

// Halfway between two samples of a slope is their mean.
static void TestSmoothing() {
    Bytes sound = {0, kRepeat | kRepeated};
    for (int i = 0; i < 14; i++) {
        sound.push_back(static_cast<unsigned char>(i < 3 ? i * 2 | (i * 2 + 1) << 4 : 0x77));
    }
    Start(2, sound, 0x800);
    const std::vector<int> played = Play(1);
    // The place that is heard is two samples behind the newest, which comes every second time.
    for (int i = 5; i < 10; i++) {
        CHECK(IsNear(played[static_cast<size_t>(i + 5)] - played[static_cast<size_t>(i + 4)], 0x800, 40));
    }
}

static void TestVolume() {
    Bytes sound;
    AddFlat(sound, 4, kRepeat | kRepeated);
    Start(3, sound);
    SetVoiceVolume(3, 0x1000, -0x2000);
    CHECK(IsNear(Play(1)[100], 0x1000) && IsNear(Play(1, 1)[100], -0x2000));
    SetVoiceVolume(3, 0, 0x7000);
    CHECK(Play(1)[100] == 0 && IsNear(Play(1, 1)[100], 0x4000));
    // Voices add up, and what is too loud is cut off.
    Start(4, sound);
    CHECK(IsNear(Play(1)[100], 0x4000) && IsNear(Play(1, 1)[100], 0x7FFF, 4));
    AddFlat(sound, 7, kRepeat | kRepeated);
    Start(5, Bytes(sound.begin() + 16, sound.end()), kPitchOne, 0x200);
    CHECK(Play(1, 1)[100] == 32767);
    StopVoice(5);
    StopVoice(3);
    StopVoice(4);
    Play(1);
}

static void TestEnvelope() {
    Bytes sound;
    AddFlat(sound, 7, kRepeat | kRepeated);
    const auto start = [&](int first, int second) {
        Start(6, sound);
        SetVoiceEnvelope(6, first, second);
        StartVoice(6, 0x100);
    };
    const auto level = [](double part) { return 0x7000 * part; };
    // Adds 7 at each sample, so it's at its loudest after 0x7FFF / 7 = 4681. Then it takes 8 away: 4096.
    start(11 << 10 | 0xFF, 0x5FC0 | 11);
    std::vector<int> played = Play(20);
    CHECK(IsNear(played[2000], level(2000 * 7 / 32768.0), 10));
    CHECK(IsNear(played[4000], level(4000 * 7 / 32768.0), 10));
    CHECK(IsNear(played[4700], level(1), 10) && IsNear(played[5119], level(1), 10));
    StopVoice(6);
    played = Play(15);
    CHECK(IsNear(played[1000], level(1 - 1000 * 8 / 32768.0), 10) && IsVoicePlaying(6));
    played = Play(2);
    CHECK(played[4096 - 3840 + 2] == 0 && !IsVoicePlaying(6));
    // An exponential attack rises at a quarter of the speed above 0x6000: 3511 samples, then 4 * 1170.
    start(0x8000 | 11 << 10 | 0xFF, 0x5FC0);
    played = Play(40);
    CHECK(IsNear(played[3000], level(3000 * 7 / 32768.0), 10));
    CHECK(IsNear(played[3511 + 2000], level(0.75 + 500 * 7 / 32768.0), 20));
    CHECK(IsNear(played[3511 + 4700], level(1), 10));
    // It decays to 4 * 0x800 of 0x8000 and stays there. A shift of 11 takes 8 / 32768 of the level each time, rounded
    // up: 8 for 4096 / 8 samples, then 7 for 4096 / 7, and so on. Half is gone after 2600, and it stops after 4989.
    start(11 << 4 | 3, 0x5FC0);
    played = Play(30);
    CHECK(IsNear(played[2600], level(0.5), 20) && IsNear(played[4900], level(0.25 + 89 * 3 / 32768.0), 20));
    CHECK(IsNear(played[7600], level(0.25), 10));
    // A sustain that falls by 8 at each 16th sample: half is gone after 32768.
    start(0xFF, 0x4000 | 15 << 8);
    played = Play(129);
    CHECK(IsNear(played[32768], level(0.5), 60));
    // One that rises again after the decay.
    start(3, 11 << 8);
    played = Play(10);
    CHECK(IsNear(played[2000], level(0.25 + 2000 * 7 / 32768.0), 500));
    // The slowest release never ends.
    start(0xFF, 0x5FC0 | 31);
    Play(1);
    StopVoice(6);
    CHECK(IsNear(Play(200)[51199], level(1), 10) && IsVoicePlaying(6));
}

int main(int argc, char** argv) {
    const TestCase cases[] = {{"memory", TestMemory}, {"repeat", TestRepeat},    {"end", TestEnd},
                              {"pitch", TestPitch},   {"filters", TestFilters},  {"smoothing", TestSmoothing},
                              {"volume", TestVolume}, {"envelope", TestEnvelope}};
    return RunCase(cases, argc, argv);
}
