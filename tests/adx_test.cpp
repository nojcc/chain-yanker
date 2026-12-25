// Checks the ADX decoder with blocks worked out by hand and with computed tones.
#include <string>
#include <vector>

#include <SDL3/SDL_main.h>

#include "made_up_sound.h"

static std::string HeaderError(const Bytes& data) {
    AdxInfo info;
    const char* error = Adx_ReadHeader(data.data(), data.size(), &info);
    return error ? error : "";
}

static void TestHeader() {
    AdxOptions options;
    options.channels = 2;
    const Bytes plain = MakeAdxHeader(5000, options);
    AdxInfo info;
    CHECK(Adx_ReadHeader(plain.data(), plain.size(), &info) == nullptr);
    CHECK(info.channels == 2 && info.rate == 48000 && info.length == 5000 && info.dataOffset == 0x60);
    CHECK(!info.hasLoop && !info.isScrambled);
    // For 700 of 48000: a = 1.41421356 - cos(0.09162979) = 0.41840863, b = 0.41421356,
    // c = (a - sqrt(a * a - b * b)) / b = 0.86745, and the factors are 8192 * c and -4096 * c * c.
    CHECK(info.factors[0] == 7106 && info.factors[1] == -3082);
    // With a cutoff of 0, a is b, so c is 1.
    options.cutoff = 0;
    const Bytes low = MakeAdxHeader(5000, options);
    CHECK(Adx_ReadHeader(low.data(), low.size(), &info) == nullptr);
    CHECK(info.factors[0] == 8192 && info.factors[1] == -4096);

    options.loopStart = 64;
    options.loopEnd = 4001;
    options.isScrambled = true;
    const Bytes loop = MakeAdxHeader(5000, options);
    CHECK(Adx_ReadHeader(loop.data(), loop.size(), &info) == nullptr);
    CHECK(info.hasLoop && info.loopStart == 64 && info.loopEnd == 4001 && info.isScrambled);
    // The start of the file is enough.
    CHECK(Adx_ReadHeader(loop.data(), ADX_HEADER_SIZE, &info) == nullptr && info.hasLoop);

    CHECK(HeaderError(Bytes(10)) == "it isn't an ADX file");
    CHECK(HeaderError(Pattern(100, 3)) == "it isn't an ADX file");
    const auto changed = [&](size_t offset, uint32_t value, int size) {
        Bytes data = loop;
        PutBig(&data, offset, value, size);
        return HeaderError(data);
    };
    CHECK(changed(0x5A, 0, 1) == "its header has no end");
    CHECK(changed(2, 2, 2) == "its header has no end");
    const std::string kind = "it's a kind of ADX file that isn't supported";
    CHECK(changed(4, 2, 1) == kind && changed(5, 20, 1) == kind && changed(6, 8, 1) == kind);
    CHECK(changed(18, 3, 1) == kind && changed(19, 9, 1) == kind);
    CHECK(changed(7, 0, 1) == "its header is wrong" && changed(7, 3, 1) == "its header is wrong");
    CHECK(changed(8, 0, 4) == "its header is wrong" && changed(12, 0x80000000, 4) == "its header is wrong");
    CHECK(changed(40, 65, 4) == "its loop is wrong" && changed(40, 4032, 4) == "its loop is wrong");
    CHECK(changed(48, 5001, 4) == "its loop is wrong");
}

// A block with this scale and these first four samples' bits. The other bits are 0.
static Bytes Block(uint32_t stored, unsigned char first, unsigned char second) {
    Bytes data(18);
    PutBig(&data, 0, stored, 2);
    data[2] = first;
    data[3] = second;
    return data;
}

static void TestBlocks() {
    AdxInfo info = {};
    info.channels = 1;
    info.factors[0] = 4096; // 1 and -1/2
    info.factors[1] = -2048;
    AdxKey key = {};
    AdxState state = Adx_Start(&info, &key);
    short samples[128];
    // The scale is 100, and the bits are 1, -1, 7 and -8:
    //  100
    //  100 - 100 = 0
    //  0 - 50 + 700 = 650
    //  650 - 0 - 800 = -150
    //  -150 - 325 = -475
    //  -475 + 75 = -400
    const Bytes one = Block(99, 0x1F, 0x78);
    CHECK(Adx_Decode(&info, &key, &state, one.data(), 1, samples) == 1);
    CHECK(samples[0] == 100 && samples[1] == 0 && samples[2] == 650 && samples[3] == -150);
    CHECK(samples[4] == -475 && samples[5] == -400);
    CHECK(state.last[0][0] == samples[31] && state.last[0][1] == samples[30]);

    // A half is rounded down: 3 / 2 and -3 / 2 give 1 and -2.
    info.factors[0] = 2048;
    info.factors[1] = 0;
    state = Adx_Start(&info, &key);
    state.last[0][0] = 3;
    const Bytes none = Block(0, 0, 0);
    CHECK(Adx_Decode(&info, &key, &state, none.data(), 1, samples) == 1 && samples[0] == 1 && samples[1] == 0);
    state.last[0][0] = -3;
    CHECK(Adx_Decode(&info, &key, &state, none.data(), 1, samples) == 1 && samples[0] == -2 && samples[1] == -1);

    // 7 * 8192 and -8 * 8192 don't fit in 16 bits. Only 13 bits of the scale count.
    info.factors[0] = 0;
    state = Adx_Start(&info, &key);
    const Bytes loud = Block(0x7FFF, 0x78, 0x10);
    CHECK(Adx_Decode(&info, &key, &state, loud.data(), 1, samples) == 1);
    CHECK(samples[0] == 32767 && samples[1] == -32768 && samples[2] == 8192 && samples[3] == 0);
}

// Two channels take turns, a block each, and share the numbers that unscramble them.
static void TestScrambled() {
    AdxInfo info = {};
    info.channels = 2;
    info.isScrambled = 1;
    const AdxKey key = {0x1234, 5, 7};
    // The numbers are 0x1234, 0x1234 * 5 + 7 = 0x5B0B and 0x5B0B * 5 + 7 = 0x1C73E, of which
    // 15 bits are left: 0x473E. The fourth is 0x473E * 5 + 7 = 0x1643D, or 0x643D.
    AdxState state = Adx_Start(&info, &key);
    Bytes data;
    const uint32_t numbers[] = {0x1234, 0x5B0B, 0x473E, 0x643D};
    for (uint32_t i = 0; i < 4; i++) {
        const Bytes block = Block(numbers[i] ^ (i * 10 + 9), 0x12, 0);
        data.insert(data.end(), block.begin(), block.end());
    }
    short samples[128];
    CHECK(Adx_Decode(&info, &key, &state, data.data(), 2, samples) == 2);
    CHECK(samples[0] == 10 && samples[1] == 20 && samples[2] == 20 && samples[3] == 40);
    CHECK(samples[64] == 30 && samples[65] == 40 && samples[66] == 60 && samples[67] == 80);
    // A mark in the place of a scale ends the file.
    PutBig(&data, 36, 0x8001, 2);
    state = Adx_Start(&info, &key);
    CHECK(Adx_Decode(&info, &key, &state, data.data(), 2, samples) == 1);
}

static void TestKey() {
    // Every number in the table is one more than its place, so without a word the key is
    // 0x101, 0x201 and 0x301. The letter "A", 0x41, has the factor 0xC2, and
    // 0x101 * 0xC2 = 0xC2C2, of which 10 bits are left: 0x2C2. The next number is 0x2C3.
    short table[ADX_TABLE_LENGTH];
    for (int i = 0; i < ADX_TABLE_LENGTH; i++) {
        table[i] = static_cast<short>(i + 1);
    }
    AdxKey key = Adx_MakeKey("", table);
    CHECK(key.start == 0x101 && key.factor == 0x201 && key.step == 0x301);
    key = Adx_MakeKey("A", table);
    CHECK(key.start == 0x2C3 && key.factor == 0xC3 && key.step == 0x2C3);
    // Then "B", with 0xC3: 0x2C3 * 0xC3 = 0x21A89, so 0x289 and 0x28A. 0xC3 * 0xC3 = 0x9489, so 0x8A.
    key = Adx_MakeKey("AB", table);
    CHECK(key.start == 0x28A && key.factor == 0x8A && key.step == 0x28A);
}

static void TestTones() {
    const std::vector<short> tones = MakeTones({440, 1000}, 10001);
    for (const bool isScrambled : {false, true}) {
        AdxOptions options;
        options.channels = 2;
        options.isScrambled = isScrambled;
        const Bytes data = MakeAdx(tones, options);
        const std::vector<short> decoded = DecodeAdx(data, MadeUpKey());
        CHECK(decoded.size() == tones.size());
        int worst = 0;
        for (size_t i = 0; i < tones.size(); i++) {
            worst = std::max(worst, std::abs(decoded[i] - tones[i]));
        }
        CHECK(worst < 200); // of 8000
        // With another key it's noise.
        const AdxKey other = Adx_MakeKey("something else", KeyTable().data());
        CHECK((DecodeAdx(data, other) == decoded) == !isScrambled);
    }
}

int main(int, char**) {
    TestHeader();
    TestBlocks();
    TestScrambled();
    TestKey();
    TestTones();
    if (sFailures) {
        std::fprintf(stderr, "%d checks failed\n", sFailures);
    }
    return sFailures ? 1 : 0;
}
