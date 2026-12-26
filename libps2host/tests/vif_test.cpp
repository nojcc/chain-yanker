// Checks VIF1 on made-up chains of packets: how it unpacks data into the memory of vector unit 1, and starts programs.
#include <cstdint>
#include <cstring>
#include <initializer_list>
#include <vector>

#include "assembler.h"
#include "graphics/chip.h"
#include "graphics/memory.h"
#include "graphics/renderer.h"
#include "graphics/vector_unit.h"
#include "ps2host/graphics.h"
#include "ps2host/memory.h"
#include "test.h"

using namespace Ps2Host;
using namespace Assembler;

using Words = std::vector<std::uint32_t>;

constexpr std::size_t kWords = 0x4000;
static std::uint32_t* const sMemory = static_cast<std::uint32_t*>(PointerTo(0x200000));

static std::uint32_t Command(std::uint32_t command, std::uint32_t value = 0, std::uint32_t count = 0) {
    return command << 24 | count << 16 | value;
}

static std::uint32_t Cycle(std::uint32_t read, std::uint32_t written) {
    return Command(0x01, written << 8 | read);
}

static Words operator+(Words a, const Words& b) {
    a.insert(a.end(), b.begin(), b.end());
    return a;
}

// Sends the words in one transfer, after two that the tag has room for.
static bool Send(Words words) {
    while (words.size() % 4 != 2) {
        words.push_back(0);
    }
    CHECK(words.size() + 2 <= kWords);
    sMemory[0] = 7u << 28 | static_cast<std::uint32_t>(words.size() / 4);
    sMemory[1] = 0;
    std::memcpy(&sMemory[2], words.data(), words.size() * 4);
    return SendChain(kVif1, AddressOf(sMemory));
}

// Sends them in as many transfers as it takes with 2 words in each tag and nothing after it.
static bool SendInParts(Words words) {
    while (words.size() % 2 != 0) {
        words.push_back(0);
    }
    for (std::size_t i = 0; i < words.size(); i += 2) {
        std::uint32_t* tag = &sMemory[i * 2];
        tag[0] = (i + 2 < words.size() ? 1u : 7u) << 28;
        tag[1] = 0;
        tag[2] = words[i];
        tag[3] = words[i + 1];
    }
    return SendChain(kVif1, AddressOf(sMemory));
}

static void Start() {
    ResetGraphics();
    CHECK(OpenMemory());
    CHECK(Send({Cycle(1, 1)}));
    // So that a field that stays as it was can be told from one that is set to 0.
    std::memset(vectorMemory, 0xEE, sizeof(vectorMemory));
}

static bool IsAt(int address, std::uint32_t x, std::uint32_t y, std::uint32_t z, std::uint32_t w) {
    const Vector& v = vectorMemory[address];
    if (v.field[0] == x && v.field[1] == y && v.field[2] == z && v.field[3] == w) {
        return true;
    }
    std::fprintf(stderr, "at %d: %X %X %X %X\n", address, v.field[0], v.field[1], v.field[2], v.field[3]);
    return false;
}

static const std::uint32_t kOld = 0xEEEEEEEE;

// An unpack code: how many numbers a vector has and of how many bits, by the numbers for them.
static std::uint32_t UnpackTo(std::uint32_t address, std::uint32_t count, int numbers, int bits, bool isSigned = true) {
    const std::uint32_t size = bits == 32 ? 0 : bits == 16 ? 1 : bits == 8 ? 2 : 3;
    return Command(0x60 | static_cast<std::uint32_t>(numbers - 1) << 2 | size, address | (isSigned ? 0 : 1u << 14),
                   count);
}

static const std::uint32_t kMasked = 0x10u << 24, kAfterTop = 1u << 15;

static void TestFormats() {
    Start();
    // One number fills all four fields. The data ends with a whole word, and the code after it is read again.
    CHECK(Send({UnpackTo(0, 2, 1, 32), 7, 0x80000001, UnpackTo(2, 3, 1, 16), 0x80007FFF, 0xAAAA1234,
                UnpackTo(5, 2, 1, 16, false), 0x80007FFF, UnpackTo(7, 5, 1, 8), 0x80FF7F01, 0xAAAAAA02,
                UnpackTo(12, 1, 1, 8, false), 0xAAAAAA80, UnpackTo(13, 1, 1, 32), 9}));
    CHECK(IsAt(0, 7, 7, 7, 7) && IsAt(1, 0x80000001, 0x80000001, 0x80000001, 0x80000001));
    CHECK(IsAt(2, 0x7FFF, 0x7FFF, 0x7FFF, 0x7FFF) && IsAt(3, 0xFFFF8000, 0xFFFF8000, 0xFFFF8000, 0xFFFF8000));
    CHECK(IsAt(4, 0x1234, 0x1234, 0x1234, 0x1234));
    CHECK(IsAt(5, 0x7FFF, 0x7FFF, 0x7FFF, 0x7FFF) && IsAt(6, 0x8000, 0x8000, 0x8000, 0x8000));
    CHECK(vectorMemory[7].field[0] == 1 && vectorMemory[8].field[1] == 0x7F && vectorMemory[9].field[2] == ~0u);
    CHECK(vectorMemory[10].field[3] == 0xFFFFFF80 && vectorMemory[11].field[0] == 2);
    CHECK(IsAt(12, 0x80, 0x80, 0x80, 0x80) && IsAt(13, 9, 9, 9, 9) && IsAt(14, kOld, kOld, kOld, kOld));

    // Two and three numbers.
    Start();
    CHECK(Send({UnpackTo(0, 1, 2, 32), 1, 2, UnpackTo(1, 2, 2, 16), 0xFFFE0001, 0x00040003, UnpackTo(3, 3, 2, 8, false),
                0x04030201, 0xAAAA0605, UnpackTo(6, 1, 3, 32), 1, 2, 3, UnpackTo(7, 2, 3, 16), 0xFFFE0001, 0x00040003,
                0x00060005, UnpackTo(9, 1, 3, 8), 0xAA0302FF}));
    const auto has = [](int address, std::uint32_t x, std::uint32_t y) {
        return vectorMemory[address].field[0] == x && vectorMemory[address].field[1] == y;
    };
    CHECK(has(0, 1, 2) && has(1, 1, 0xFFFFFFFE) && has(2, 3, 4) && has(3, 1, 2) && has(4, 3, 4) && has(5, 5, 6));
    CHECK(has(6, 1, 2) && has(7, 1, 0xFFFFFFFE) && has(8, 4, 5) && has(9, 0xFFFFFFFF, 2));
    CHECK(vectorMemory[6].field[2] == 3 && vectorMemory[7].field[2] == 3 && vectorMemory[8].field[2] == 6);
    CHECK(vectorMemory[9].field[2] == 3);

    // Four, and a colour in 16 bits: 5 for each of three numbers and 1 for the last, at the top of 8.
    Start();
    CHECK(Send({UnpackTo(0, 1, 4, 32), 1, 2, 3, 4, UnpackTo(1, 1, 4, 16), 0xFFFE0001, 0x80000003, UnpackTo(2, 2, 4, 8),
                0x80FF7F01, 0x04030201, UnpackTo(4, 1, 4, 8, false), 0x80FF7F01, UnpackTo(5, 3, 4, 5), 0x8000FFFF,
                0xAAAA0001 | 2 << 5 | 3 << 10}));
    CHECK(IsAt(0, 1, 2, 3, 4) && IsAt(1, 1, 0xFFFFFFFE, 3, 0xFFFF8000) && IsAt(2, 1, 0x7F, ~0u, 0xFFFFFF80));
    CHECK(IsAt(3, 1, 2, 3, 4) && IsAt(4, 1, 0x7F, 0xFF, 0x80));
    CHECK(IsAt(5, 0xF8, 0xF8, 0xF8, 0x80) && IsAt(6, 0, 0, 0, 0x80) && IsAt(7, 8, 16, 24, 0));

    // A count of 0 is 256, and the memory starts over at its end.
    Start();
    Words words = {UnpackTo(1000, 0, 1, 32)};
    for (std::uint32_t i = 0; i < 256; i++) {
        words.push_back(i);
    }
    CHECK(Send(words));
    CHECK(IsAt(1000, 0, 0, 0, 0) && IsAt(1023, 23, 23, 23, 23) && IsAt(0, 24, 24, 24, 24));
    CHECK(IsAt(231, 255, 255, 255, 255) && IsAt(232, kOld, kOld, kOld, kOld));
}

static void TestCycles() {
    // Writes 2 vectors of every 3.
    Start();
    CHECK(Send({Cycle(3, 2), UnpackTo(10, 5, 1, 32), 1, 2, 3, 4, 5}));
    CHECK(IsAt(10, 1, 1, 1, 1) && IsAt(11, 2, 2, 2, 2) && IsAt(12, kOld, kOld, kOld, kOld) && IsAt(13, 3, 3, 3, 3));
    CHECK(IsAt(14, 4, 4, 4, 4) && IsAt(15, kOld, kOld, kOld, kOld) && IsAt(16, 5, 5, 5, 5));

    // Reads 1 vector of every 3, and fills the rest from the row. The count is of the ones written.
    Start();
    CHECK(Send(
        {Command(0x30), 100, 200, 300, 400, Cycle(1, 3), UnpackTo(10, 5, 1, 32), 1, 2, UnpackTo(20, 1, 1, 32), 3}));
    CHECK(IsAt(10, 1, 1, 1, 1) && IsAt(11, 100, 200, 300, 400) && IsAt(12, 100, 200, 300, 400));
    CHECK(IsAt(13, 2, 2, 2, 2) && IsAt(14, 100, 200, 300, 400) && IsAt(15, kOld, kOld, kOld, kOld));
    CHECK(IsAt(20, 3, 3, 3, 3));
}

static void TestMasks() {
    // For each field: the data, the row, the column or nothing. The four lines are for the vectors of a cycle, and the
    // last one is for all after it too. Read from x, which is in the lowest bits.
    Start();
    const std::uint32_t mask = 0xE4 | 0x39u << 8 | 0x4Eu << 16 | 0x93u << 24;
    const Words settings = {Command(0x20), mask, Command(0x30), 10, 20, 30, 40, Command(0x31), 50, 60, 70, 80};
    CHECK(Send(settings + Words{Cycle(5, 5), UnpackTo(0, 5, 1, 32) | kMasked, 1, 2, 3, 4, 5}));
    CHECK(IsAt(0, 1, 20, 50, kOld)); // data, row, column, nothing
    CHECK(IsAt(1, 10, 60, kOld, 2)); // row, column, nothing, data
    CHECK(IsAt(2, 70, kOld, 3, 40)); // column, nothing, data, row
    CHECK(IsAt(3, kOld, 4, 30, 80)); // nothing, data, row, column
    CHECK(IsAt(4, kOld, 5, 30, 80));
    // Each cycle starts with the first line again. Without the bit for it, the mask does nothing.
    CHECK(Send({Cycle(1, 1), UnpackTo(5, 2, 1, 32) | kMasked, 6, 7, UnpackTo(7, 1, 1, 32), 8}));
    CHECK(IsAt(5, 6, 20, 50, kOld) && IsAt(6, 7, 20, 50, kOld) && IsAt(7, 8, 8, 8, 8));

    // Adding the row, and keeping the sum in the row. Only what comes from the data counts.
    Start();
    CHECK(Send(settings + Words{Command(0x05, 1),
                                UnpackTo(0, 2, 4, 32),
                                1,
                                2,
                                3,
                                4,
                                5,
                                6,
                                7,
                                0xFFFFFFFF,
                                Command(0x05, 2),
                                UnpackTo(2, 2, 4, 32),
                                1,
                                2,
                                3,
                                4,
                                5,
                                6,
                                7,
                                8,
                                UnpackTo(4, 2, 1, 32) | kMasked,
                                1,
                                2,
                                Command(0x05, 0),
                                UnpackTo(6, 1, 1, 32),
                                3}));
    CHECK(IsAt(0, 11, 22, 33, 44) && IsAt(1, 15, 26, 37, 39));
    CHECK(IsAt(2, 11, 22, 33, 44) && IsAt(3, 16, 28, 40, 52));
    CHECK(IsAt(4, 17, 28, 50, kOld) && IsAt(5, 19, 28, 50, kOld) && IsAt(6, 3, 3, 3, 3));
}

static std::uint32_t WordOf(const std::vector<Pair>& pairs, int address) {
    return Command(0x4A, static_cast<std::uint32_t>(address), static_cast<std::uint32_t>(pairs.size()));
}

// A program that stores where its data is, and the other number that it can read, in the next vector from 100 on.
static std::vector<Pair> WritePlaces() {
    return WithEnd({{kNop, Lower3(0x68, 0, 2, 0)},
                    {kNop, Lower3(0x69, 0, 3, 0)},
                    {kNop, StoreInteger(kX, 2, 1, 100)},
                    {kNop, StoreInteger(kY, 3, 1, 100)},
                    {kNop, AddValue(1, 1, 1)}});
}

static void TestPlaces() {
    Start();
    const std::vector<Pair> program = WritePlaces();
    const std::uint32_t start = Command(0x14, 8);
    // From 300 on and from 300 + 50 on, in turn. The offset starts that over.
    CHECK(Send(Words{WordOf(program, 8)} + WordsOf(program) +
               Words{Command(0x03, 300),
                     Command(0x02, 50),
                     Command(0x04, 5),
                     UnpackTo(1, 1, 1, 32) | kAfterTop,
                     1,
                     start,
                     UnpackTo(1, 1, 1, 32) | kAfterTop,
                     2,
                     Command(0x04, 6),
                     start,
                     UnpackTo(1, 1, 1, 32) | kAfterTop,
                     3,
                     UnpackTo(1, 1, 1, 32),
                     4,
                     start,
                     start,
                     Command(0x02, 60),
                     start,
                     start,
                     start}));
    CHECK(IsAt(301, 3, 3, 3, 3) && IsAt(351, 2, 2, 2, 2) && IsAt(1, 4, 4, 4, 4));
    CHECK(IsAt(100, 300, 5, kOld, kOld) && IsAt(101, 350, 6, kOld, kOld) && IsAt(102, 300, 6, kOld, kOld));
    CHECK(IsAt(103, 350, 6, kOld, kOld) && IsAt(104, 300, 6, kOld, kOld) && IsAt(105, 360, 6, kOld, kOld));
    CHECK(IsAt(106, 300, 6, kOld, kOld) && IsAt(107, kOld, kOld, kOld, kOld));
}

static void TestPrograms() {
    // A program in two parts. The second code goes on after the first part, and the third starts it again.
    std::vector<Pair> program = WithEnd({{kNop, AddValue(1, 1, 1)}, {kNop, StoreInteger(kX, 1, 0, 10)}});
    const std::vector<Pair> second = WithEnd({{kNop, StoreInteger(kY, 1, 0, 10)}});
    program.insert(program.end(), second.begin(), second.end());
    const Words words = Words{WordOf(program, 100)} + WordsOf(program) +
                        Words{Command(0x15, 100), Command(0x17), Command(0x15, 100), Command(0x11)};
    Start();
    CHECK(Send(words));
    CHECK(IsAt(10, 2, 1, kOld, kOld));
    // The same if codes and their data come in small parts.
    Start();
    CHECK(SendInParts(words));
    CHECK(IsAt(10, 2, 1, kOld, kOld));

    // Everything together: corners come packed, a program makes a packet of them, and VIF1 passes on another.
    for (const auto send : {Send, SendInParts}) {
        Start();
        WriteRegister(kFrame, 1ull << 16);
        WriteRegister(kZbuf, 1ull << 32);
        WriteRegister(kScissor, 63ull << 16 | 63ull << 48);
        WriteRegister(kTest, 1ull << 16 | 1ull << 17);
        // The corners go from whole pixels to 16ths, and then into the packet that is after them.
        const std::vector<Pair> draw = WithEnd({{kNop, Lower3(0x68, 0, 1, 0)},
                                                {kNop, Load(kXyzw, 1, 1, 0)},
                                                {kNop, Load(kXyzw, 2, 1, 1)},
                                                {Upper2(16, kXyzw, 1, 1), kNothing},
                                                {Upper2(16, kXyzw, 2, 2), kNothing},
                                                {Upper2(21, kXyzw, 1, 1), kNothing},
                                                {Upper2(21, kXyzw, 2, 2), AddValue(2, 1, 2)},
                                                {kNop, Store(kXyzw, 1, 1, 4)},
                                                {kNop, Store(kXyzw, 2, 1, 5)},
                                                {kNop, SendToChip(2)}});
        const Words packet = {0x8001, 6u << 15 | 1u << 14 | 3u << 28, 0x551, 0, 0x11, 0x22, 0x33, 0x80};
        // Another packet, for one pixel at 20, 20 in the colour 0xAB.
        const Words direct = {0x8001, 1u << 26 | 3u << 28, 0x551, 0, 0xAB, 0, 20 << 4 | 20 << 20,
                              0,      21 << 4 | 21 << 20,  0,     0, 0};
        CHECK(send(Words{WordOf(draw, 0)} + WordsOf(draw) +
                   Words{Command(0x03, 500), Command(0x02, 100), UnpackTo(0, 2, 2, 8) | kAfterTop, 0x04060201,
                         UnpackTo(2, 2, 4, 32) | kAfterTop} +
                   packet + Words{Command(0x14, 0), Command(0x50, 3)} + direct));
        FinishDrawing();
        const auto pixel = [](int x, int y) { return ReadPixel({0, 1, kColour32}, x, y); };
        CHECK(pixel(1, 2) == 0x80332211 && pixel(5, 3) == 0x80332211 && pixel(6, 3) == 0 && pixel(5, 4) == 0);
        CHECK(pixel(0, 2) == 0 && pixel(20, 20) == 0xAB && pixel(21, 20) == 0);
    }
}

static void TestBroken() {
    Start();
    CHECK(!Send({Command(0x40)})); // there is no such code
    // A code without its data doesn't take the start of the next chain.
    CHECK(Send({UnpackTo(0, 8, 4, 32), 1}));
    CHECK(Send({UnpackTo(3, 1, 1, 32), 5}) && IsAt(3, 5, 5, 5, 5) && IsAt(0, kOld, kOld, kOld, kOld));
    // What codes have set stays for the next chain, until everything starts over.
    CHECK(Send({Command(0x30), 1, 2, 3, 4, Cycle(1, 2)}) && Send({UnpackTo(4, 2, 1, 32), 6}));
    CHECK(IsAt(4, 6, 6, 6, 6) && IsAt(5, 1, 2, 3, 4));
    ResetGraphics();
    CHECK(Send({UnpackTo(4, 2, 1, 32), 6, 7}) && IsAt(4, 6, 6, 6, 6) && IsAt(5, 7, 7, 7, 7) && IsAt(3, 0, 0, 0, 0));
    // A program that doesn't end stops the chain, and so does a packet without an end the packet only.
    const std::vector<Pair> endless = {{kNop, Lower(0x20, 0, 0, 0, -1)}, {kNop, kNothing}};
    CHECK(!Send(Words{WordOf(endless, 0)} + WordsOf(endless) + Words{Command(0x14, 0)}));
    const std::vector<Pair> empty = WithEnd({{kNop, SendToChip(0)}});
    ResetGraphics();
    CHECK(Send(Words{WordOf(empty, 0)} + WordsOf(empty) + Words{Command(0x14, 0), UnpackTo(3, 1, 1, 32), 5}));
    CHECK(IsAt(3, 5, 5, 5, 5));
}

int main(int argc, char** argv) {
    return RunCase({{"formats", TestFormats},
                    {"cycles", TestCycles},
                    {"masks", TestMasks},
                    {"places", TestPlaces},
                    {"programs", TestPrograms},
                    {"broken", TestBroken}},
                   argc, argv);
}
