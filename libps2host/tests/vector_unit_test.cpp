// Checks vector unit 1 on made-up programs, against values worked out by hand from the rules of each instruction.
#include "graphics/vector_unit.h"

#include <cfenv>
#include <cmath>
#include <cstdint>
#include <initializer_list>
#include <vector>

#include "assembler.h"
#include "graphics/memory.h"
#include "ps2host/graphics.h"
#include "test.h"

using namespace Ps2Host;
using namespace Assembler;

static void Load(const std::vector<Pair>& pairs, int address = 0) {
    const std::vector<std::uint32_t> words = WordsOf(pairs);
    WriteProgram(address, reinterpret_cast<const unsigned char*>(words.data()), static_cast<int>(pairs.size()));
}

static void Run(const std::vector<Pair>& pairs) {
    Load(WithEnd(pairs));
    CHECK(RunProgram(0, 0, 0));
}

static void Set(int address, float x, float y, float z, float w) {
    vectorMemory[address] = {{BitsOf(x), BitsOf(y), BitsOf(z), BitsOf(w)}};
}

static bool IsAt(int address, std::uint32_t x, std::uint32_t y, std::uint32_t z, std::uint32_t w) {
    const Vector& v = vectorMemory[address];
    if (v.field[0] == x && v.field[1] == y && v.field[2] == z && v.field[3] == w) {
        return true;
    }
    std::fprintf(stderr, "at %d: %08X %08X %08X %08X\n", address, v.field[0], v.field[1], v.field[2], v.field[3]);
    return false;
}

static bool Is(int address, float x, float y, float z, float w) {
    return IsAt(address, BitsOf(x), BitsOf(y), BitsOf(z), BitsOf(w));
}

// A program that loads registers 1 to 4 from the start of memory, runs these upper instructions far enough apart, and
// stores registers 10 and up from address 10 on.
static void RunUpper(std::initializer_list<Code> uppers, int stored) {
    std::vector<Pair> pairs;
    for (Code i = 1; i <= 4; i++) {
        pairs.push_back({kNop, Assembler::Load(kXyzw, i, 0, static_cast<int>(i))});
    }
    for (const Code upper : uppers) {
        pairs.push_back({upper, kNothing});
    }
    for (int i = 10; i < 10 + stored; i++) {
        pairs.push_back({kNop, Store(kXyzw, static_cast<Code>(i), 0, i)});
    }
    Run(pairs);
}

static void TestArithmetic() {
    Set(1, 1, 2, 3, 4);
    Set(2, 10, -20, 30, -40);
    Set(3, 0.5f, 100, -100, 8);
    // Add, subtract and multiply every field, then some fields with one of another register: x, then w. What isn't
    // named stays as it was, which is 0.
    RunUpper({Add(kXyzw, 10, 1, 2), Subtract(kXyzw, 11, 1, 2), Multiply(kXyzw, 12, 1, 2), Upper(0, kX | kZ, 13, 1, 2),
              Upper(4 + 3, kY | kW, 14, 1, 2), Upper(24 + 1, kXyz, 15, 1, 2)},
             6);
    CHECK(Is(10, 11, -18, 33, -36) && Is(11, -9, 22, -27, 44) && Is(12, 10, -40, 90, -160));
    CHECK(Is(13, 11, 0, 13, 0) && Is(14, 0, 42, 0, 44) && Is(15, -20, -40, -60, 0));

    // With the accumulator: 1 * 10, plus 2 * 0.5 and so on in each field, then minus the same.
    RunUpper({Upper2(42, kXyzw, 1, 2), Upper(41, kXyzw, 10, 1, 3), Upper(45, kXyzw, 11, 1, 3),
              // Sums with one field each, as in a product with a matrix.
              Upper2(24 + 0, kXyzw, 1, 3), Upper2(8 + 1, kXyzw, 2, 3), Upper(8 + 3, kXyzw, 12, 1, 0),
              // Add to it, subtract from it.
              Upper2(40, kXyzw, 1, 1), Upper2(45, kXyzw, 1, 3), Upper(41, kXyzw, 13, 0, 0)},
             4);
    CHECK(Is(10, 10.5f, 160, -210, -128) && Is(11, 9.5f, -240, 390, -192));
    // 0.5 * (1, 2, 3, 4) + 100 * (10, -20, 30, -40) + 1 * (1, 2, 3, 4)
    CHECK(Is(12, 1001.5f, -1997, 3004.5f, -3994));
    // (1, 2, 3, 4) * 2 - (1, 2, 3, 4) * (0.5, 100, -100, 8) + (0, 0, 0, 1)
    CHECK(Is(13, 1.5f, -196, 306, -23));

    // The larger and the smaller, by field and against one field. Then without the sign.
    RunUpper({Upper(43, kXyzw, 10, 1, 3), Upper(47, kXyzw, 11, 1, 3), Upper(16 + 2, kXyzw, 12, 2, 1),
              Upper(20 + 2, kXyzw, 13, 2, 1), Upper2(29, kXyzw, 2, 14)},
             5);
    CHECK(Is(10, 1, 100, 3, 8) && Is(11, 0.5f, 2, -100, 4));
    CHECK(Is(12, 10, 3, 30, 3) && Is(13, 3, -20, 3, -40) && Is(14, 10, 20, 30, 40));

    // The cross product of (1, 2, 3) and (10, -20, 30): (2*30 - 3*-20, 3*10 - 1*30, 1*-20 - 2*10). w stays, which is 8
    // from the last program.
    RunUpper({Upper2(46, kXyz, 1, 2), Upper(46, kXyz, 10, 2, 1)}, 1);
    CHECK(Is(10, 120, 0, -40, 8));
}

static void TestNumbers() {
    const std::uint32_t kLargest = 0x7F7FFFFF;
    // Results are cut off: 1 plus 3 / 4 of its last bit is 1.
    Set(1, 1, 1, 1e30f, 1e-30f);
    vectorMemory[2] = {{0x33C00000, 0x32000000, BitsOf(1e30f), BitsOf(1e-30f)}};
    Set(3, 0, 0, -1e30f, -1e-30f);
    RunUpper({Add(kX, 10, 1, 2),
              // 1 minus a quarter of the last bit before it. That is less than 1, but nothing so small counts.
              Subtract(kY, 10, 1, 2),
              // Too large, and too small. The sign stays.
              Multiply(kZ | kW, 10, 1, 2), Multiply(kZ | kW, 11, 3, 2)},
             2);
    CHECK(IsAt(10, 0x3F800000, 0x3F800000, kLargest, 0));
    CHECK(vectorMemory[11].field[2] == (kLargest | 0x80000000) && vectorMemory[11].field[3] == 0x80000000);

    // 1 / 3 is 0x3EAAAAAA.AA and the root of 5 is 0x400F1BBC.DC. Dividing by 0 gives the largest number, and a root
    // leaves out the sign.
    Set(1, 1, -1, -5, 0);
    Set(2, 3, 0, 5, 0);
    const auto quotient = [](Code division) {
        Run({{kNop, Assembler::Load(kXyzw, 1, 0, 1)},
             {kNop, Assembler::Load(kXyzw, 2, 0, 2)},
             {kNop, division},
             {kNop, kWaitForQuotient},
             {AddQuotient(kX, 3, 0), kNothing},
             {kNop, Store(kX, 3, 0, 10)}});
        return vectorMemory[10].field[0];
    };
    const auto root = [](Code field) { return Lower3(0x39, field << 23, 1, 0); };
    CHECK(quotient(Divide(1, 0, 2, 0)) == 0x3EAAAAAA && quotient(root(2)) == 0x400F1BBC);
    CHECK(quotient(Divide(1, 0, 2, 1)) == kLargest && quotient(Divide(1, 1, 2, 1)) == (kLargest | 0x80000000));
    CHECK(quotient(Divide(1, 3, 2, 1)) == kLargest);
    // 3 divided by the root of 1.
    CHECK(quotient(Lower3(0x3A, 0 << 21 | 0 << 23, 1, 2)) == BitsOf(3));

    // Only one bit below the last one of the larger number counts: 1 - (1 / 8 + 1 / 2^26) is 7 / 8.
    Set(1, 1, 0, 0, 0);
    vectorMemory[2] = {{0x3E000001, 0, 0, 0}};
    RunUpper({Subtract(kX, 10, 1, 2)}, 1);
    CHECK(vectorMemory[10].field[0] == 0x3F600000);

    // What isn't a number elsewhere is a large one here. Numbers with nothing in the exponent are 0.
    vectorMemory[1] = {{0x7FC00000, 0xFF800000, 0x00000001, 0x807FFFFF}};
    Set(2, 1, 1, 1, 1);
    RunUpper({Multiply(kXyzw, 10, 1, 2)}, 1);
    CHECK(IsAt(10, kLargest, kLargest | 0x80000000, 0, 0x80000000));

    // The processor goes back to how it rounded before.
    CHECK(std::fegetround() == FE_TONEAREST);
}

static void TestConversions() {
    // To whole numbers with 0, 4, 12 and 15 bits after the point. They're cut off, and stay in range.
    Set(1, 1.9f, -1.9f, 3e9f, -3e9f);
    Set(2, 1.53125f, -2.5f, 0, 1);
    RunUpper({Upper2(20, kXyzw, 1, 10), Upper2(21, kXyzw, 2, 11), Upper2(22, kXyzw, 2, 12), Upper2(23, kXyzw, 2, 13)},
             4);
    CHECK(IsAt(10, 1, ~0u, 0x7FFFFFFF, 0x80000000));
    CHECK(IsAt(11, 24, static_cast<std::uint32_t>(-40), 0, 16));
    CHECK(IsAt(12, 6272, static_cast<std::uint32_t>(-10240), 0, 4096));
    CHECK(IsAt(13, 50176, static_cast<std::uint32_t>(-81920), 0, 32768));

    // And back. 2^24 + 1 doesn't fit in a fraction.
    vectorMemory[1] = {{24, static_cast<std::uint32_t>(-40), 0x01000001, 4096}};
    RunUpper({Upper2(16, kXyzw, 1, 10), Upper2(17, kXyzw, 1, 11), Upper2(18, kW, 1, 12), Upper2(19, kW, 1, 13)}, 4);
    CHECK(Is(10, 24, -40, 16777216, 4096) && Is(11, 1.5f, -2.5f, 1048576, 256));
    CHECK(vectorMemory[12].field[3] == BitsOf(1) && vectorMemory[13].field[3] == BitsOf(0.125f));
}

static void TestIntegers() {
    vectorMemory[0] = {{0x12345, 0, 0xFFFF, 0x8000}};
    Run({
        {kNop, AddValue(1, 0, 0x7FFF)},              // 0x7FFF
        {kNop, AddValue(1, 1, 0x7FFF)},              // 0xFFFE
        {kNop, 0x09u << 25 | 2 << 16 | 0 << 11 | 5}, // 2 = 0 - 5 = 0xFFFB
        {kNop, Lower2(0x32, 0x1D, 2, 3)},            // 3 = 2 + -3 = 0xFFF8
        {kNop, Lower2(0x30, 4, 1, 2)},               // 4 = 0xFFFE + 0xFFFB = 0xFFF9
        {kNop, Lower2(0x31, 5, 0, 1)},               // 5 = 0 - 0xFFFE = 2
        {kNop, Lower2(0x34, 6, 1, 4)},               // 6 = 0xFFFE & 0xFFF9 = 0xFFF8
        {kNop, Lower2(0x35, 7, 5, 6)},               // 7 = 2 | 0xFFF8 = 0xFFFA
        {kNop, AddValue(0, 0, 7)},                   // register 0 stays 0
        {kNop, StoreInteger(kX, 1, 0, 10)},
        {kNop, StoreInteger(kY | kZ, 2, 0, 10)},
        {kNop, StoreInteger(kW, 3, 0, 10)},
        {kNop, StoreInteger(kX, 4, 0, 11)},
        {kNop, StoreInteger(kY, 5, 0, 11)},
        {kNop, StoreInteger(kZ, 6, 0, 11)},
        {kNop, StoreInteger(kW, 7, 0, 11)},
        {kNop, StoreInteger(kXyzw, 0, 0, 12)},
        // From memory and from a register, of which 16 bits count. Back in a register, the sign fills the rest.
        {kNop, Lower(0x04, kX, 8, 0)},
        {kNop, Lower3(0x3E, kZ, 9, 0)},
        {kNop, Assembler::Load(kXyzw, 1, 0, 0)},
        {kNop, Lower3(0x3C, 3 << 21, 10, 1)},
        {kNop, Lower3(0x3D, kXyzw, 2, 8)},
        {kNop, Lower3(0x3D, kXyzw, 3, 10)},
        {kNop, Store(kXyzw, 2, 0, 13)},
        {kNop, Store(kXyzw, 3, 0, 14)},
        {kNop, Lower3(0x3F, kXyzw, 9, 9)}, // at 0xFFFF, which is the last address
    });
    CHECK(IsAt(10, 0xFFFE, 0xFFFB, 0xFFFB, 0xFFF8) && IsAt(11, 0xFFF9, 2, 0xFFF8, 0xFFFA) && IsAt(12, 0, 0, 0, 0));
    CHECK(IsAt(13, 0x2345, 0x2345, 0x2345, 0x2345) && IsAt(14, 0xFFFF8000, 0xFFFF8000, 0xFFFF8000, 0xFFFF8000));
    CHECK(IsAt(1023, 0xFFFF, 0xFFFF, 0xFFFF, 0xFFFF));
}

static void TestMemory() {
    for (int i = 0; i < 4; i++) {
        Set(100 + i, static_cast<float>(i), 10, 20, 30);
    }
    Set(1022, 7, 7, 7, 7);
    Run({
        {kNop, AddValue(1, 0, 101)},
        {kNop, Lower3(0x34, kXyzw, 1, 1)},         // address 101, then 102
        {kNop, Lower3(0x34, kXyzw, 2, 1)},         // address 102, then 103
        {kNop, Lower3(0x36, kX, 3, 1)},            // down to 102
        {kNop, Assembler::Load(kY, 3, 1, -2)},     // address 100
        {kNop, Assembler::Load(kXyzw, 4, 0, -2)},  // address 1022
        {kNop, Assembler::Load(kXyzw, 0, 0, 100)}, // register 0 never changes
        {kNop, AddValue(2, 0, 200)},
        {kNop, Lower3(0x35, kXyzw, 2, 1)},   // at 200, then 201
        {kNop, Lower3(0x35, kXyzw, 2, 2)},   // at 201, then 202
        {kNop, Lower3(0x37, kX | kW, 2, 3)}, // down to 201, which keeps y and z
        {kNop, Store(kXyzw, 4, 2, 9)},       // at 210
        {kNop, Store(kXyzw, 0, 2, 10)},      // at 211
        {kNop, Lower3(0x31, kXyzw, 5, 2)},   // each field moves to the one before it
        {kNop, Store(kXyzw, 5, 2, 11)},      // at 212
        {kNop, StoreInteger(kX, 1, 0, 213)},
        {kNop, StoreInteger(kY, 2, 0, 213)},
    });
    CHECK(Is(200, 1, 10, 20, 30) && Is(201, 2, 10, 20, 0) && Is(210, 7, 7, 7, 7) && Is(211, 0, 0, 0, 1));
    CHECK(Is(212, 10, 20, 30, 2) && IsAt(213, 102, 201, 0, 0));
}

// Runs a jump over an instruction that marks an address, and says whether it was taken. The pair after a jump always
// runs.
static bool IsTaken(Code jump, int value) {
    vectorMemory[10] = vectorMemory[11] = {};
    Run({
        {kNop, AddValue(1, 0, static_cast<Code>(value) & 0x7FFF)},
        {kNop, AddValue(2, 0, 3)},
        {kNop, value < 0 ? 0x09u << 25 | 1 << 16 | static_cast<Code>(-value) : kNothing},
        {kNop, jump},
        {kNop, StoreInteger(kX, 2, 0, 10)},
        {kNop, StoreInteger(kX, 2, 0, 11)},
    });
    CHECK(vectorMemory[10].field[0] == 3);
    return vectorMemory[11].field[0] == 0;
}

static void TestJumps() {
    const auto jump = [](Code number) { return Lower(number, 0, 0, 1, 2); };
    CHECK(IsTaken(Lower(0x20, 0, 0, 0, 2), 0));
    CHECK(IsTaken(Lower(0x28, 0, 2, 1, 2), 3) && !IsTaken(Lower(0x28, 0, 2, 1, 2), 4));   // the same
    CHECK(!IsTaken(Lower(0x29, 0, 2, 1, 2), 3) && IsTaken(Lower(0x29, 0, 2, 1, 2), 4));   // different
    CHECK(IsTaken(jump(0x2C), -1) && !IsTaken(jump(0x2C), 0) && !IsTaken(jump(0x2C), 1)); // below 0
    CHECK(!IsTaken(jump(0x2D), -1) && !IsTaken(jump(0x2D), 0) && IsTaken(jump(0x2D), 1)); // above 0
    CHECK(IsTaken(jump(0x2E), -1) && IsTaken(jump(0x2E), 0) && !IsTaken(jump(0x2E), 1));  // not above
    CHECK(!IsTaken(jump(0x2F), -1) && IsTaken(jump(0x2F), 0) && IsTaken(jump(0x2F), 1));  // not below

    // A loop that adds 5 + 4 + 3 + 2 + 1, and counts in the pair after the jump.
    Run({
        {kNop, AddValue(3, 0, 0)},
        {kNop, AddValue(2, 0, 0)},
        {kNop, AddValue(1, 0, 5)},
        {kNop, Lower2(0x30, 2, 2, 1)},
        {kNop, Lower2(0x32, 0x1F, 1, 1)}, // 1 less
        {kNop, Lower(0x29, 0, 1, 0, -3)},
        {kNop, Lower2(0x32, 1, 3, 3)}, // 1 more
        {kNop, StoreInteger(kX, 2, 0, 20)},
        {kNop, StoreInteger(kY, 3, 0, 20)},
    });
    CHECK(vectorMemory[20].field[0] == 15 && vectorMemory[20].field[1] == 5);

    // A function that is called twice, at 6. It comes back to the pair after the one that follows the call.
    Run({
        {kNop, Lower(0x21, 0, 15, 0, 5)}, // 0: call
        {kNop, AddValue(1, 0, 30)},
        {kNop, Lower(0x21, 0, 15, 0, 3)}, // 2: call
        {kNop, AddValue(1, 0, 31)},
        {kNop, Lower(0x20, 0, 0, 0, 4)}, // 4: over it
        {kNop, kNothing},
        {kNop, StoreInteger(kXyzw, 15, 1, 0)}, // 6
        {kNop, Lower(0x24, 0, 0, 15)},
        {kNop, kNothing},
    });
    CHECK(vectorMemory[30].field[0] == 2 && vectorMemory[31].field[0] == 4);
}

static void TestTiming() {
    Set(1, 6, 1, -1, 5);
    Set(2, 2, 4, 0, 0);
    const Pair kIdle = {kNop, kNothing};
    const Pair load1 = {kNop, Assembler::Load(kXyzw, 1, 0, 1)}, load2 = {kNop, Assembler::Load(kXyzw, 2, 0, 2)};
    const auto storeAll = [](std::vector<Pair> pairs) {
        for (int i = 10; i < 14; i++) {
            pairs.push_back({kNop, Store(kXyzw, static_cast<Code>(i), 0, i)});
        }
        return pairs;
    };

    // A quotient arrives after 7 cycles. Until then there's the one from before: 1 / 4, then 6 / 2.
    Run(storeAll({load1,
                  load2,
                  {kNop, Divide(1, 1, 2, 1)},
                  {kNop, kWaitForQuotient},
                  {kNop, Divide(1, 0, 2, 0)},
                  kIdle,
                  kIdle,
                  kIdle,
                  kIdle,
                  kIdle,
                  {AddQuotient(kX, 10, 0), kNothing},
                  {AddQuotient(kX, 11, 0), kNothing}}));
    CHECK(vectorMemory[10].field[0] == BitsOf(0.25f) && vectorMemory[11].field[0] == BitsOf(3));

    // Waiting for it holds up the whole pair, and so does another division.
    Run(storeAll({load1,
                  load2,
                  {kNop, Divide(1, 1, 2, 1)},
                  {AddQuotient(kX, 10, 0), kWaitForQuotient},
                  {kNop, Divide(1, 0, 2, 0)},
                  {AddQuotient(kX, 11, 0), kNothing},
                  {AddQuotient(kX, 12, 0), Divide(1, 1, 2, 1)}}));
    CHECK(vectorMemory[10].field[0] == BitsOf(0.25f) && vectorMemory[11].field[0] == BitsOf(0.25f));
    CHECK(vectorMemory[12].field[0] == BitsOf(3));

    // A pair that needs a register from the pair before waits 3 cycles, so the one after it is the 7th. If it needs
    // another field of the register, it doesn't wait.
    for (const Code field : {kX, kY}) {
        Run(storeAll({load1,
                      load2,
                      {kNop, Divide(1, 1, 2, 1)},
                      {kNop, kWaitForQuotient},
                      {kNop, Divide(1, 0, 2, 0)},
                      kIdle,
                      {Add(kX, 5, 1, 1), kNothing},
                      {Add(field, 6, 5, 5), kNothing},
                      {AddQuotient(kX, 10, 0), kNothing}}));
        CHECK(vectorMemory[10].field[0] == BitsOf(field == kX ? 3 : 0.25f));
    }

    // Flags arrive after 4 cycles: those of 0 - 6, then those of 6 + 6, then those of -1 * 1 in y and 0 * 0 in w.
    Run({load1,
         load2,
         {kNop, AddValue(1, 0, 0xFF)},
         kIdle,
         kIdle,
         kIdle,
         {Subtract(kX, 0, 0, 1), kNothing},
         {Add(kX, 0, 1, 1), kNothing},
         {Upper(24 + 2, kY | kZ, 0, 1, 1), kNothing},
         {kNop, AndFlags(2, 1)},
         {kNop, AndFlags(3, 1)},
         {kNop, AndFlags(4, 1)},
         {kNop, AndFlags(5, 1)},
         {kNop, StoreInteger(kX, 3, 0, 10)},
         {kNop, StoreInteger(kY, 4, 0, 10)},
         {kNop, StoreInteger(kZ, 5, 0, 10)}});
    CHECK(IsAt(10, 0x80, 0, 0x40, 0));

    // The same across a jump, where the subtraction is the pair after it.
    Run({load1,
         {kNop, AddValue(1, 0, 0xFF)},
         kIdle,
         kIdle,
         kIdle,
         {Add(kX, 0, 1, 1), kNothing},
         kIdle,
         kIdle,
         kIdle,
         {kNop, Lower(0x20, 0, 0, 0, 2)},
         {Subtract(kX, 0, 0, 1), kNothing},
         kIdle,
         kIdle,
         kIdle,
         {kNop, AndFlags(3, 1)},
         {kNop, AndFlags(4, 1)},
         {kNop, StoreInteger(kX, 3, 0, 10)},
         {kNop, StoreInteger(kY, 4, 0, 10)}});
    CHECK(vectorMemory[10].field[0] == 0 && vectorMemory[10].field[1] == 0x80);
}

static void TestFlags() {
    // x, y, z and w: below 0, 0, too small, too large. The highest bit of each four is x.
    Set(1, -1, 0, 1e-30f, 1e30f);
    Set(2, 1, 1, 1e-10f, 1e30f);
    const Pair kIdle = {kNop, kNothing};
    const Pair load1 = {kNop, Assembler::Load(kXyzw, 1, 0, 1)}, load2 = {kNop, Assembler::Load(kXyzw, 2, 0, 2)};
    Run({load1,
         load2,
         {Multiply(kXyzw, 0, 1, 2), kNothing},
         kIdle,
         kIdle,
         kIdle,
         {kNop, Lower(0x1B, 0, 1, 0)}, // 1 = flags | 0
         {kNop, Lower(0x18, 0, 2, 1)},
         {kNop, Lower(0x18, 0, 3, 0)}, // whether they're the same as 1, and as 0
         {Multiply(kX, 0, 1, 2), kNothing},
         kIdle,
         kIdle,
         kIdle,
         {kNop, Lower(0x1B, 0, 4, 0)},
         {kNop, StoreInteger(kX, 1, 0, 10)},
         {kNop, StoreInteger(kY, 2, 0, 10)},
         {kNop, StoreInteger(kZ, 3, 0, 10)},
         {kNop, StoreInteger(kW, 4, 0, 10)}});
    CHECK(IsAt(10, 0x1286, 1, 0, 0x80));

    // Clipping by 5: x above it, y below -5, z between. A second time, x and z are below.
    Set(1, 6, -7, 5, -5);
    Set(2, -6, 0, -5.5f, 1);
    Run({load1,
         load2,
         kIdle,
         {ClipBy(1, 1), kNothing},
         {ClipBy(2, 1), kNothing},
         kIdle,
         kIdle,
         {kNop, GetClips(3)},
         {kNop, GetClips(4)},
         {kNop, 0x12u << 25 | 0x22},
         {kNop, StoreInteger(kX, 1, 0, 11)}, // any of these
         {kNop, 0x12u << 25 | 0x1D},
         {kNop, StoreInteger(kY, 1, 0, 11)}, // none of these
         {kNop, 0x13u << 25 | 0xFFFD9D},
         {kNop, StoreInteger(kZ, 1, 0, 11)}, // all others
         {kNop, 0x10u << 25 | 0x262},
         {kNop, StoreInteger(kW, 1, 0, 11)}, // exactly these
         {kNop, 0x11u << 25 | 0x123456},
         kIdle,
         kIdle,
         kIdle,
         {kNop, GetClips(5)},
         {kNop, StoreInteger(kX, 3, 0, 10)},
         {kNop, StoreInteger(kY, 4, 0, 10)},
         {kNop, StoreInteger(kZ, 5, 0, 10)}});
    CHECK(vectorMemory[10].field[0] == 0x9 && vectorMemory[10].field[1] == 0x262 && vectorMemory[10].field[2] == 0x456);
    CHECK(IsAt(11, 1, 0, 1, 1));
}

static void TestPairs() {
    // Neither instruction sees what the other one does.
    Set(1, 1, 2, 3, 4);
    Set(2, 10, 20, 30, 40);
    const Pair kIdle = {kNop, kNothing};
    const std::vector<Pair> load = {{kNop, Assembler::Load(kXyzw, 1, 0, 1)}, {kNop, Assembler::Load(kXyzw, 2, 0, 2)}};
    const auto run = [&](std::vector<Pair> pairs) {
        pairs.insert(pairs.begin(), load.begin(), load.end());
        pairs.push_back({kNop, Store(kXyzw, 1, 0, 10)});
        pairs.push_back({kNop, Store(kXyzw, 2, 0, 11)});
        Run(pairs);
    };
    // Storing and loading a register that the other one writes or reads.
    run({{Add(kXyzw, 1, 2, 2), Store(kXyzw, 1, 0, 12)}});
    CHECK(Is(12, 1, 2, 3, 4) && Is(10, 20, 40, 60, 80));
    run({{Add(kXyzw, 1, 2, 2), Assembler::Load(kXyzw, 2, 0, 1)}});
    CHECK(Is(10, 20, 40, 60, 80) && Is(11, 1, 2, 3, 4));
    // Each reads what the other one writes.
    run({{Add(kXyzw, 1, 2, 0), Lower3(0x30, kXyzw, 2, 1)}});
    CHECK(Is(10, 10, 20, 30, 41) && Is(11, 1, 2, 3, 4));
    // Both write the same register.
    run({{Add(kX, 1, 2, 2), Assembler::Load(kXyzw, 1, 0, 2)}});
    CHECK(Is(10, 20, 2, 3, 4));
    // The I register, which has 5 from before when it's set to 7.
    run({SetNumber(5), SetNumber(7, AddNumber(kX, 1, 0)), {AddNumber(kY, 1, 0), kNothing}});
    CHECK(Is(10, 5, 7, 3, 4));
    // A quotient that starts while the one from before is read: 10 / 2, then 10 divided by that.
    run({{kNop, Divide(2, 0, 1, 1)},
         kIdle,
         {AddQuotient(kX, 1, 0), kWaitForQuotient},
         {AddQuotient(kY, 1, 0), Divide(2, 0, 1, 0)},
         {AddQuotient(kZ, 1, 0), kNothing},
         {AddQuotient(kW, 1, 1), kWaitForQuotient}});
    CHECK(Is(10, 5, 5, 5, 6));
}

static void TestFunctions() {
    const auto function = [](Code number, Code field) {
        vectorMemory[10] = {};
        Run({{kNop, Assembler::Load(kXyzw, 1, 0, 1)},
             {kNop, Lower3(number, field << 21, 0, 1)},
             {kNop, Lower3(0x7B, 0, 0, 0)}, // wait for it
             {kNop, Lower3(0x64, kX, 2, 0)},
             {kNop, Store(kXyzw, 2, 0, 10)}});
        float result;
        std::memcpy(&result, &vectorMemory[10].field[0], sizeof(result));
        return result;
    };
    const auto isNear = [](double a, double b) { return std::fabs(a - b) < 1e-6; };
    Set(1, 2, 3, 6, 0.5f);
    CHECK(function(0x70, 0) == 49 && function(0x72, 0) == 7 && function(0x76, 0) == 11.5f);
    CHECK(isNear(function(0x71, 0), 1.0 / 49) && isNear(function(0x73, 0), 1.0 / 7));
    CHECK(function(0x7A, 3) == 2 && isNear(function(0x78, 0), std::sqrt(2.0)) &&
          isNear(function(0x79, 0), 1 / std::sqrt(2.0)));
    CHECK(isNear(function(0x7C, 3), std::sin(0.5)) && isNear(function(0x7D, 3), std::atan(0.5)));
    CHECK(isNear(function(0x74, 0), std::atan2(3, 2)) && isNear(function(0x75, 0), std::atan2(6, 2)));
    CHECK(isNear(function(0x7E, 3), std::exp(-0.5)));

    // The result arrives late too: after 12 cycles for a sum. Waiting ends one before that, but only the next pair can
    // read it.
    function(0x7A, 3);
    std::vector<Pair> pairs = {{kNop, Assembler::Load(kXyzw, 1, 0, 1)}, {kNop, Lower3(0x76, 0, 0, 1)}};
    pairs.insert(pairs.end(), 10, {kNop, kNothing});
    pairs.push_back({kNop, Lower3(0x64, kX, 2, 0)});
    pairs.push_back({kNop, Lower3(0x64, kY, 2, 0)});
    pairs.push_back({kNop, Store(kXyzw, 2, 0, 10)});
    Run(pairs);
    CHECK(vectorMemory[10].field[0] == BitsOf(2) && vectorMemory[10].field[1] == BitsOf(11.5f));
}

static void TestRandom() {
    // From 23 bits that shift: the new one is bit 4 against bit 22. From 0x400010 both are 1.
    vectorMemory[1] = {{0x40400010, 0x00000001, 0, 0}};
    Run({
        {kNop, Assembler::Load(kXyzw, 1, 0, 1)},
        {kNop, Lower3(0x42, 0, 0, 1)}, // start with x
        {kNop, Lower3(0x41, kX, 2, 0)},
        {kNop, Lower3(0x40, kY, 2, 0)},
        {kNop, Lower3(0x43, 1 << 21, 0, 1)}, // change by y
        {kNop, Lower3(0x41, kZ, 2, 0)},
        {kNop, Lower3(0x40, kW, 2, 0)},
        {kNop, Store(kXyzw, 2, 0, 10)},
    });
    CHECK(IsAt(10, 0x3FC00010, 0x3F800020, 0x3F800021, 0x3F800042));

    // It comes back to where it started only after all other values: 2^23 - 1 of them.
    vectorMemory[1] = {{1, 0, 0, 0}};
    Run({{kNop, Assembler::Load(kXyzw, 1, 0, 1)}, {kNop, Lower3(0x42, 0, 0, 1)}});
    Load(WithEnd({{kNop, AddValue(1, 0, 1024)},
                  {kNop, Lower2(0x32, 0x1F, 1, 1)},
                  {kNop, Lower3(0x40, 0, 0, 0)},
                  {kNop, Lower3(0x40, 0, 0, 0)},
                  {kNop, Lower(0x29, 0, 1, 0, -4)},
                  {kNop, Lower3(0x40, kX, 2, 0)},
                  {kNop, Lower3(0x41, kX, 2, 0)},
                  {kNop, Store(kX, 2, 0, 10)}}));
    int count = 0;
    std::uint32_t value = 0;
    // 3 * 1024 values a run, so the start comes up at the end of one after this many runs of 2^23 - 1 in total.
    while (count < 100) {
        CHECK(RunProgram(0, 0, 0));
        count++;
        value = vectorMemory[10].field[0];
        CHECK(value != 0x3F800001 && value != 0x3F800000);
    }
}

static void TestEnd() {
    // The pair after the one that ends the program still runs, and the next program can go on after that.
    Load({{kNop | kEnd, AddValue(1, 1, 1)},
          {kNop, StoreInteger(kX, 1, 0, 10)},
          {kNop, AddValue(1, 1, 10)},
          {kNop | kEnd, Lower3(0x68, 0, 2, 0)},
          {kNop, StoreInteger(kX, 1, 0, 11)},
          {kNop, Lower3(0x69, 0, 3, 0)},
          {kNop | kEnd, Lower(0x20, 0, 0, 0, -7)}, // back to 0, once the pair after this has run
          {kNop, StoreInteger(kY, 3, 0, 11)}});
    CHECK(RunProgram(0, 100, 200) && vectorMemory[10].field[0] == 1 && vectorMemory[11].field[0] == 0);
    CHECK(ContinueProgram(101, 201) && vectorMemory[11].field[0] == 11);
    CHECK(ContinueProgram(102, 202) && vectorMemory[11].field[1] == 202);
    CHECK(ContinueProgram(103, 203) && vectorMemory[10].field[0] == 12);
    Load(WithEnd({{kNop, StoreInteger(kZ, 2, 0, 11)}}));
    CHECK(RunProgram(0, 0, 0) && vectorMemory[11].field[2] == 101);

    // Where a jump and the end come together, one more pair runs at the place that the jump goes to.
    Load({{kNop, Lower(0x20, 0, 0, 0, 3)},
          {kNop | kEnd, AddValue(1, 0, 1)},
          {kNop, AddValue(1, 1, 0x10)},
          {kNop, AddValue(1, 1, 0x20)},
          {kNop, AddValue(1, 1, 0x40)},
          {kNop | kEnd, AddValue(1, 1, 0x80)},
          {kNop, StoreInteger(kX, 1, 0, 12)}});
    CHECK(RunProgram(0, 0, 0) && ContinueProgram(0, 0) && vectorMemory[12].field[0] == 1 + 0x40 + 0x80);

    // Other programs in the same place, and the first one again.
    for (int i = 0; i < 3; i++) {
        for (Code value = 1; value <= 2; value++) {
            Run({{kNop, AddValue(1, 0, value)}, {kNop, StoreInteger(kX, 1, 0, 13)}});
            CHECK(vectorMemory[13].field[0] == value);
        }
    }

    // Past the end of the memory, a program goes on at the start.
    Load(WithEnd({{kNop, StoreInteger(kY, 1, 0, 13)}}));
    Load({{kNop, AddValue(1, 0, 77)}}, kProgramMemorySize - 1);
    CHECK(RunProgram(kProgramMemorySize - 1, 0, 0) && vectorMemory[13].field[1] == 77);

    // One that never ends is stopped.
    Load({{kNop, Lower(0x20, 0, 0, 0, -1)}, {kNop, kNothing}});
    CHECK(!RunProgram(0, 0, 0));
}

static void TestChip() {
    // A program writes the corners of a rectangle, from 2 on, into a packet at the end of memory and sends it.
    ResetGraphics();
    WriteRegister(0x4C, 1ull << 16);                // the buffer to draw to is 64 pixels wide
    WriteRegister(0x4E, 1ull << 32);                // without depth
    WriteRegister(0x40, 63ull << 16 | 63ull << 48); // the area to draw in
    WriteRegister(0x47, 1ull << 16 | 1ull << 17);   // no tests
    const std::uint64_t tag[2] = {1 | 1ull << 15 | 1ull << 46 | 6ull << 47 | 3ull << 60, 0x551};
    std::memcpy(&vectorMemory[1022], tag, sizeof(tag));
    vectorMemory[1023] = {{0x11, 0x22, 0x33, 0x80}};
    Set(2, 4.5f, 8, 0, 0);
    Set(3, 6, 10, 0, 0);
    Run({{kNop, Assembler::Load(kXyzw, 1, 0, 2)},
         {kNop, Assembler::Load(kXyzw, 2, 0, 3)},
         {Upper2(21, kXyzw, 1, 3), AddValue(1, 0, 1022)},
         {Upper2(21, kXyzw, 2, 4), kNothing},
         {kNop, Store(kXyzw, 3, 0, 0)},
         {kNop, Store(kXyzw, 4, 0, 1)},
         {kNop, SendToChip(1)}});
    const auto pixel = [](int x, int y) { return ReadPixel({0, 1, kColour32}, x, y); };
    CHECK(pixel(4, 8) == 0 && pixel(5, 8) == 0x80332211 && pixel(5, 9) == 0x80332211);
    CHECK(pixel(6, 9) == 0 && pixel(5, 7) == 0 && pixel(5, 10) == 0);
}

int main(int argc, char** argv) {
    return RunCase({{"arithmetic", TestArithmetic},
                    {"numbers", TestNumbers},
                    {"conversions", TestConversions},
                    {"integers", TestIntegers},
                    {"memory", TestMemory},
                    {"jumps", TestJumps},
                    {"timing", TestTiming},
                    {"flags", TestFlags},
                    {"pairs", TestPairs},
                    {"functions", TestFunctions},
                    {"random", TestRandom},
                    {"end", TestEnd},
                    {"chip", TestChip}},
                   argc, argv);
}
