#include "ps2host/audio.h"

#include <cmath>
#include <vector>

#include "audio/mixer.h"
#include "test.h"

using namespace Ps2Host;

// The second byte of a block.
const int kEnd = 1, kRepeat = 3, kRepeated = 4;

// So fast that it takes one sample.
const Slope kUp = {kSoundRate, false}, kDown = {-kSoundRate, false}, kStill = {0, false};
const Envelope kFlat = {kUp, kDown, 1, kStill, kDown};

using Bytes = std::vector<unsigned char>;

// Adds a block of 28 equal samples: level is from -8 to 7, each 0x1000 >> shift.
static void AddFlat(Bytes& sound, int level, int flags, int filterAndShift = 0) {
    sound.push_back(static_cast<unsigned char>(filterAndShift));
    sound.push_back(static_cast<unsigned char>(flags));
    sound.insert(sound.end(), 14, static_cast<unsigned char>((level & 15) * 0x11));
}

static Sound* Decode(const Bytes& bytes) {
    return DecodeSound(bytes.data(), static_cast<int>(bytes.size()));
}

static void Start(int voice, const Bytes& bytes, double rate = kSoundRate, const Envelope& envelope = kFlat) {
    Sound* sound = Decode(bytes);
    CHECK(sound);
    SetVoiceRate(voice, rate);
    SetVoiceEnvelope(voice, envelope);
    SetVoiceVolume(voice, 1, 1);
    StartVoice(voice, sound);
    FreeSound(sound); // the voice still has it
}

// What the left or the right side plays next. A voice hears a sound's first sample after three others.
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

static bool IsNear(double value, double wanted, double most = 2) {
    if (std::abs(value - wanted) > most) {
        std::fprintf(stderr, "%f isn't near %f\n", value, wanted);
        return false;
    }
    return true;
}

static void TestDecode() {
    Bytes bytes;
    AddFlat(bytes, 3, 0);
    CHECK(!DecodeSound(bytes.data(), 0) && !DecodeSound(bytes.data(), 15));
    // Without a block that ends it, a sound ends with its last whole block.
    AddFlat(bytes, 3, 0);
    bytes.push_back(0);
    Start(0, bytes);
    const std::vector<int> played = Play(1);
    CHECK(IsNear(played[55], 0x3000) && played[60] == 0 && !IsVoicePlaying(0));
    // There are no such voices.
    Sound* sound = Decode(bytes);
    StartVoice(-1, sound);
    StartVoice(kVoiceCount, sound);
    FreeSound(sound);
    CHECK(!IsVoicePlaying(-1) && !IsVoicePlaying(kVoiceCount) && !IsVoicePlaying(0));
}

// Three blocks at different levels. The last repeats from the second.
static void TestRepeat() {
    Bytes sound;
    AddFlat(sound, 1, 0);
    AddFlat(sound, 2, kRepeated);
    AddFlat(sound, -3, kRepeat);
    Start(5, sound);
    const std::vector<int> played = Play(4);
    for (int block = 0; block < 36; block++) {
        const int level = block == 0 ? 0x1000 : block % 2 ? 0x2000 : -0x3000;
        CHECK(IsNear(played[static_cast<size_t>(block * 28 + 15)], level));
    }
    CHECK(IsVoicePlaying(5));
    StopVoice(5);
    Play(1);
    CHECK(!IsVoicePlaying(5));
    CHECK(Play(1)[0] == 0);
}

// A block that starts with 0x1000 and then adds 15/16 of the sample before to each one. It repeats itself, so its first
// sample adds that to the block's last one: 0x1000 grows to 0x1000 / (1 - (15/16)^28).
static void TestSettle() {
    Bytes sound = {1 << 4, kRepeat | kRepeated, 0x01};
    sound.insert(sound.end(), 13, 0);
    Start(7, sound);
    const std::vector<int> played = Play(16);
    const double part = std::pow(15 / 16.0, 28), tenth = std::pow(15 / 16.0, 10);
    double first = 0;
    for (size_t pass = 0; pass < 140; pass++) {
        first = 0x1000 + first * part;
        CHECK(IsNear(played[3 + pass * 28 + 10], first * tenth, 10));
    }
    CHECK(IsNear(first, 4900.3, 0.1));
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
    Start(0, sound);
    StopVoice(0);
    CHECK(!IsVoicePlaying(0));
}

// A square wave of 28 samples, at different rates. The last is above the limit.
static void TestRate() {
    Bytes sound = {0, kRepeat | kRepeated};
    sound.insert(sound.end(), 7, 0x44);
    sound.insert(sound.end(), 7, 0xCC);
    const double rates[][2] = {{24000, 128}, {32000, 170.7}, {48000, 256}, {96000, 512}, {1e9, 1024}};
    for (const auto& [rate, waves] : rates) {
        Start(47, sound, rate);
        const std::vector<int> played = Play(28);
        int rises = 0;
        for (size_t i = 1; i < played.size(); i++) {
            rises += played[i - 1] < 0 && played[i] >= 0;
        }
        CHECK(IsNear(rises, waves, 1));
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
    Start(2, sound, 24000);
    const std::vector<int> played = Play(1);
    for (int i = 5; i < 10; i++) {
        CHECK(IsNear(played[static_cast<size_t>(i + 5)] - played[static_cast<size_t>(i + 4)], 0x800, 40));
    }
}

static void TestVolume() {
    Bytes sound;
    AddFlat(sound, 4, kRepeat | kRepeated);
    Start(3, sound);
    SetVoiceVolume(3, 0.25f, -0.5f);
    CHECK(IsNear(Play(1)[100], 0x1000) && IsNear(Play(1, 1)[100], -0x2000));
    SetVoiceVolume(3, 0, 3);
    CHECK(Play(1)[100] == 0 && IsNear(Play(1, 1)[100], 0x4000));
    // Voices add up, and what is too loud is cut off.
    Start(4, sound);
    CHECK(IsNear(Play(1)[100], 0x4000) && Play(1, 1)[100] == 32767);
    SetVoiceVolume(4, 1, -1);
    CHECK(IsNear(Play(1)[100], 0x4000) && Play(1, 1)[100] == 0);
    StopVoice(3);
    StopVoice(4);
    Play(1);
}

// A second is 48000 samples.
static void TestEnvelope() {
    Bytes sound;
    AddFlat(sound, 7, kRepeat | kRepeated);
    const auto isLevel = [](int played, double level, double most = 10) {
        return IsNear(played, 0x7000 * level, most);
    };
    // Up in a tenth of a second, and down in an eighth.
    Start(6, sound, kSoundRate, {{10, false}, kDown, 1, kStill, {-8, false}});
    std::vector<int> played = Play(20);
    CHECK(isLevel(played[1200], 0.25) && isLevel(played[2400], 0.5) && isLevel(played[4700], 4700 / 4800.0));
    CHECK(isLevel(played[4801], 1) && isLevel(played[5119], 1));
    StopVoice(6);
    played = Play(23);
    CHECK(isLevel(played[3000], 0.5) && IsVoicePlaying(6));
    CHECK(Play(1)[6000 - 23 * 256 + 1] == 0 && !IsVoicePlaying(6));
    // A curved way up takes 3600 samples to 3/4, and 4800 for the rest.
    Start(6, sound, kSoundRate, {{10, true}, kDown, 1, kStill, kDown});
    played = Play(40);
    CHECK(isLevel(played[1800], 0.375) && isLevel(played[3600 + 2400], 0.875) && isLevel(played[3600 + 4810], 1));
    // A curved way down has half left after ln(2) / 10 seconds, and a quarter after twice that. There it stays.
    Start(6, sound, kSoundRate, {kUp, {-10, true}, 0.25, kStill, {-10, true}});
    played = Play(40);
    CHECK(isLevel(played[3327], 0.5) && isLevel(played[6500], 0.258, 20) && isLevel(played[10000], 0.25));
    // It's silent below 1/0x8000, which takes ln(0x2000) / 10 seconds from a quarter: 43252 samples.
    StopVoice(6);
    CHECK(isLevel(Play(168)[3327], 0.125) && IsVoicePlaying(6));
    Play(1);
    CHECK(!IsVoicePlaying(6));
    // From the sustain level it can go down or up again.
    Start(6, sound, kSoundRate, {kUp, kDown, 1, {-1, false}, kDown});
    CHECK(isLevel(Play(94)[24000], 0.5));
    Start(6, sound, kSoundRate, {kUp, {-48, true}, 0.25, {1, false}, kDown});
    CHECK(isLevel(Play(94)[1386 + 12000], 0.5, 20)); // after ln(4) / 48 seconds and a quarter of one
    // Without a release it never ends.
    Start(6, sound, kSoundRate, {kUp, kDown, 1, kStill, kStill});
    Play(1);
    StopVoice(6);
    CHECK(isLevel(Play(200)[51199], 1) && IsVoicePlaying(6));
}

static bool Is(const Slope& slope, double speed, bool isCurved = false) {
    return slope.speed == speed && slope.isCurved == isCurved;
}

// The level goes up to 0x8000, by 7 at each sample or down by 8 if the shift is 11. A shift that is one less doubles
// that, and one more halves it.
static void TestWords() {
    const double one = kSoundRate / double(0x8000);
    Envelope envelope = ReadEnvelope(15 << 4 | 15, 0x7F << 6);
    CHECK(Is(envelope.attack, 7 * 2048 * one) && Is(envelope.release, -8 * 2048 * one));
    CHECK(Is(envelope.decay, -8 / 16.0 * one, true) && envelope.sustainLevel == 1 && Is(envelope.sustain, 0));
    envelope = ReadEnvelope(0x8000 | 11 << 10 | 2 << 8 | 11 << 4 | 3, 0xC000 | 12 << 8 | 3 << 6 | 0x20 | 10);
    CHECK(Is(envelope.attack, 5 * one, true) && Is(envelope.decay, -8 * one, true) && envelope.sustainLevel == 0.25);
    CHECK(Is(envelope.sustain, -5 / 2.0 * one, true) && Is(envelope.release, -16 * one, true));
    envelope = ReadEnvelope(26 << 10, 11 << 8 | 1 << 6 | 26);
    CHECK(Is(envelope.attack, 7 / 32768.0 * one) && envelope.sustainLevel == 1 / 16.0);
    CHECK(Is(envelope.sustain, 6 * one) && Is(envelope.release, -8 / 32768.0 * one));
    // It doesn't get slower than that, and the last one stands still.
    CHECK(Is(ReadEnvelope(30 << 10, 0).attack, 7 / 32768.0 * one) &&
          Is(ReadEnvelope(0, 30).release, -8 / 32768.0 * one));
    CHECK(Is(ReadEnvelope(0x7F00, 0).attack, 0) && Is(ReadEnvelope(0, 31).release, 0));
}

int main(int argc, char** argv) {
    const TestCase cases[] = {
        {"decode", TestDecode},     {"repeat", TestRepeat},   {"settle", TestSettle},       {"end", TestEnd},
        {"rate", TestRate},         {"filters", TestFilters}, {"smoothing", TestSmoothing}, {"volume", TestVolume},
        {"envelope", TestEnvelope}, {"words", TestWords}};
    return RunCase(cases, argc, argv);
}
