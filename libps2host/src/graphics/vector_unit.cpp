// How vector unit 1 runs a program.
//
// The two instructions of a pair start together, and a pair starts every cycle. A register's new value takes 4 cycles,
// and an instruction that needs it waits. Quotients and flags take as long or longer, but nothing waits for them: an
// instruction that reads one early gets the value from before, and programs make use of that. So what a program does
// depends on when each pair starts.
//
// None of that depends on the data, so it's worked out once. A program is cut into blocks that end at a jump. Each
// block becomes a list of operations for the timing that it starts with, where every read already refers to the right
// value, and what does nothing is left out. The list stays valid while the same instructions are in memory.
#include "graphics/vector_unit.h"

#include <algorithm>
#include <bit>
#include <cfenv>
#include <cmath>
#include <cstring>
#include <deque>
#include <vector>

#include <SDL3/SDL.h>

#include "graphics/chip.h"

namespace Ps2Host {

Vector vectorMemory[kVectorMemorySize];

namespace {

constexpr std::uint32_t kSign = 0x80000000, kExponent = 0x7F800000, kFraction = 0x007FFFFF;
constexpr std::uint32_t kLargest = 0x7F7FFFFF, kOne = 0x3F800000;

constexpr int kX = 1, kY = 2, kZ = 4, kW = 8, kXyz = kX | kY | kZ, kXyzw = kXyz | kW;

// The registers after the 32 that an instruction can name. Register 0 is always (0, 0, 0, 1), so what is written to it
// goes nowhere.
constexpr int kAccumulator = 32, kNowhere = 33, kSaved = 34, kRegisters = 35;
constexpr int kNowhereInteger = 16, kIntegers = 17;

// An instruction can see the flags from five times ago.
constexpr unsigned int kResultsKept = 8;

struct Unit {
    Vector registers[kRegisters];
    std::uint32_t integers[kIntegers]; // of 16 bits
    std::uint32_t number;              // the I register
    std::uint32_t random = kOne;       // the R register
    std::uint32_t quotients[2];        // the Q register before the last division, and after it
    std::uint32_t functions[2];        // the same for the P register and the slow functions

    // The last results that set flags, before what is too small became 0, and the last sets of clipping flags.
    Vector results[kResultsKept];
    int resultFields[kResultsKept];
    unsigned int resultCount;
    std::uint32_t clips[kResultsKept];
    unsigned int clipCount;

    int top, itop;
    bool isJumping;
    int destination;
    int next; // where the last program ended
    int rounding;
};
Unit unit;

// What is left of an instruction once its block is worked out.
struct Operation {
    void (*run)(Unit& unit, const Operation& operation);
    std::uint8_t target, first, second; // registers
    std::uint8_t fields;                // the lowest bit is x
    std::int32_t value;
};

// The arithmetic. The console has no infinities, and nothing between 0 and the smallest number with a full fraction. A
// result that is too large becomes the largest number, and one that is too small becomes 0. Everything is cut off, not
// rounded: the processor is set to do that while a program runs, which also takes care of results that are too large.
// The largest number is the largest finite one here, where the console has twice as much.
std::uint32_t BitsOf(float value) {
    return std::bit_cast<std::uint32_t>(value);
}

float NumberOf(std::uint32_t bits) {
    return std::bit_cast<float>(bits);
}

std::uint32_t WithoutSmall(std::uint32_t bits) {
    return (bits & kExponent) != 0 ? bits : bits & kSign;
}

std::uint32_t Clean(std::uint32_t bits) {
    // The first line is for numbers above 0, the second for those below.
    bits = static_cast<std::uint32_t>(std::min(static_cast<std::int32_t>(bits), static_cast<std::int32_t>(kLargest)));
    bits = std::min(bits, kSign | kLargest);
    return WithoutSmall(bits);
}

std::uint32_t Multiply(std::uint32_t a, std::uint32_t b) {
    return BitsOf(NumberOf(a) * NumberOf(b));
}

// The bits of a number that count when it's added to one with an exponent this much higher. Only one bit below the last
// one of the larger number does.
std::uint32_t Counted(int distance) {
    return distance <= 1 ? ~0u : distance > 24 ? 0 : ~0u << (distance - 1);
}

std::uint32_t Add(std::uint32_t a, std::uint32_t b) {
    const int distance = static_cast<int>(a >> 23 & 0xFF) - static_cast<int>(b >> 23 & 0xFF);
    return BitsOf(NumberOf(a & Counted(-distance)) + NumberOf(b & Counted(distance)));
}

std::uint32_t Divide(std::uint32_t a, std::uint32_t b) {
    a = Clean(a);
    b = Clean(b);
    if ((b & ~kSign) == 0) {
        return ((a ^ b) & kSign) | kLargest;
    }
    return WithoutSmall(BitsOf(NumberOf(a) / NumberOf(b)));
}

// Of the number without its sign.
std::uint32_t SquareRoot(std::uint32_t a) {
    return BitsOf(std::sqrt(NumberOf(Clean(a) & ~kSign)));
}

template <typename Function> Vector ForEach(const Vector& a, const Vector& b, Function function) {
    Vector result;
    for (int i = 0; i < 4; i++) {
        result.field[i] = function(a.field[i], b.field[i]);
    }
    return result;
}

template <typename Function> Vector ForEach(const Vector& a, Function function) {
    return ForEach(a, a, [&](std::uint32_t value, std::uint32_t) { return function(value); });
}

struct FieldMasks {
    Vector mask[16];
};

constexpr FieldMasks MakeFieldMasks() {
    FieldMasks masks = {};
    for (int fields = 0; fields < 16; fields++) {
        for (int i = 0; i < 4; i++) {
            masks.mask[fields].field[i] = (fields >> i & 1) != 0 ? ~0u : 0;
        }
    }
    return masks;
}
constexpr FieldMasks kFieldMasks = MakeFieldMasks();

void Write(Vector& target, const Vector& value, int fields) {
    const Vector& mask = kFieldMasks.mask[fields];
    for (int i = 0; i < 4; i++) {
        target.field[i] = (value.field[i] & mask.field[i]) | (target.field[i] & ~mask.field[i]);
    }
}

// The upper instructions: arithmetic on up to four fields.
enum Kind { kAdd, kSubtract, kMultiply, kMultiplyAdd, kMultiplySubtract, kMaximum, kMinimum };

// The second value: the same field of a register, or one value for all fields, which is a field of a register, the I
// register or the Q register.
enum Source { kEachField, kOneField, kNumber, kQuotient };

template <Source source> Vector SecondOf(const Unit& unit, const Operation& operation) {
    if constexpr (source == kEachField) {
        return unit.registers[operation.second];
    } else {
        const std::uint32_t value = source == kOneField ? unit.registers[operation.second].field[operation.value]
                                    : source == kNumber ? unit.number
                                                        : unit.quotients[operation.value];
        return {{value, value, value, value}};
    }
}

void WriteResult(Unit& unit, const Operation& operation, const Vector& result) {
    const unsigned int place = unit.resultCount++ % kResultsKept;
    unit.results[place] = result;
    unit.resultFields[place] = operation.fields;
    Write(unit.registers[operation.target], ForEach(result, WithoutSmall), operation.fields);
}

template <Kind kind, Source source> void Calculate(Unit& unit, const Operation& operation) {
    const Vector first = unit.registers[operation.first];
    const Vector second = SecondOf<source>(unit, operation);
    if constexpr (kind == kMaximum || kind == kMinimum) {
        // These compare the bits as signs and sizes, and never change them.
        Write(unit.registers[operation.target],
              ForEach(first, second,
                      [](std::uint32_t a, std::uint32_t b) {
                          const auto order = [](std::uint32_t bits) {
                              return (bits & kSign) != 0 ? ~bits : bits | kSign;
                          };
                          const bool isFirst = order(a) >= order(b);
                          return isFirst == (kind == kMaximum) ? a : b;
                      }),
              operation.fields);
    } else if constexpr (kind == kAdd || kind == kSubtract) {
        WriteResult(unit, operation, ForEach(first, second, [](std::uint32_t a, std::uint32_t b) {
                        return Add(Clean(a), Clean(kind == kAdd ? b : b ^ kSign));
                    }));
    } else {
        Vector result =
            ForEach(first, second, [](std::uint32_t a, std::uint32_t b) { return Multiply(Clean(a), Clean(b)); });
        if constexpr (kind != kMultiply) {
            result = ForEach(unit.registers[kAccumulator], result, [](std::uint32_t a, std::uint32_t b) {
                return Add(a, WithoutSmall(kind == kMultiplyAdd ? b : b ^ kSign));
            });
        }
        WriteResult(unit, operation, result);
    }
}

// The products of a cross product, which takes two of these.
Vector CrossProducts(const Unit& unit, const Operation& operation) {
    const Vector &a = unit.registers[operation.first], &b = unit.registers[operation.second];
    const Vector left = {{a.field[1], a.field[2], a.field[0], 0}}, right = {{b.field[2], b.field[0], b.field[1], 0}};
    return ForEach(left, right, [](std::uint32_t x, std::uint32_t y) { return Multiply(Clean(x), Clean(y)); });
}

void MultiplyOuter(Unit& unit, const Operation& operation) {
    WriteResult(unit, operation, CrossProducts(unit, operation));
}

void SubtractOuter(Unit& unit, const Operation& operation) {
    WriteResult(unit, operation,
                ForEach(unit.registers[kAccumulator], CrossProducts(unit, operation),
                        [](std::uint32_t a, std::uint32_t b) { return Add(Clean(a), WithoutSmall(b) ^ kSign); }));
}

void Absolute(Unit& unit, const Operation& operation) {
    Write(unit.registers[operation.target],
          ForEach(unit.registers[operation.first], [](std::uint32_t bits) { return bits & ~kSign; }), operation.fields);
}

// Between numbers and whole numbers with some bits after the point.
void ToWhole(Unit& unit, const Operation& operation) {
    const float scale = static_cast<float>(1 << operation.value);
    Write(unit.registers[operation.target],
          ForEach(unit.registers[operation.first],
                  [scale](std::uint32_t bits) {
                      const float number = NumberOf(Clean(bits)) * scale;
                      return number >= 2147483648.0f   ? 0x7FFFFFFFu
                             : number < -2147483648.0f ? 0x80000000u
                                                       : static_cast<std::uint32_t>(static_cast<std::int32_t>(number));
                  }),
          operation.fields);
}

void FromWhole(Unit& unit, const Operation& operation) {
    const float scale = 1.0f / static_cast<float>(1 << operation.value);
    Write(unit.registers[operation.target],
          ForEach(unit.registers[operation.first],
                  [scale](std::uint32_t bits) {
                      return BitsOf(static_cast<float>(static_cast<std::int32_t>(bits)) * scale);
                  }),
          operation.fields);
}

void AddClip(Unit& unit, std::uint32_t flags) {
    unit.clips[unit.clipCount++ % kResultsKept] = flags;
}

// Compares x, y and z with w and -w: 6 flags, after the ones from the last three times.
void Clip(Unit& unit, const Operation& operation) {
    const Vector& point = unit.registers[operation.first];
    const float limit = NumberOf(Clean(unit.registers[operation.second].field[3]) & ~kSign);
    std::uint32_t flags = 0;
    for (int i = 0; i < 3; i++) {
        const float value = NumberOf(Clean(point.field[i]));
        flags |= (value > limit ? 1u : 0u) << (i * 2) | (value < -limit ? 2u : 0u) << (i * 2);
    }
    AddClip(unit, (unit.clips[(unit.clipCount - 1) % kResultsKept] << 6 | flags) & 0xFFFFFF);
}

// The lower instructions: everything else.
void SetNumber(Unit& unit, const Operation& operation) {
    unit.number = static_cast<std::uint32_t>(operation.value);
}

void Save(Unit& unit, const Operation& operation) {
    unit.registers[kSaved] = unit.registers[operation.first];
}

void MoveFields(Unit& unit, const Operation& operation) {
    const Vector value = unit.registers[operation.first];
    Write(unit.registers[operation.target], value, operation.fields);
}

void RotateFields(Unit& unit, const Operation& operation) {
    const Vector& value = unit.registers[operation.first];
    const Vector rotated = {{value.field[1], value.field[2], value.field[3], value.field[0]}};
    Write(unit.registers[operation.target], rotated, operation.fields);
}

Vector& MemoryAt(const Unit& unit, int integer, int offset) {
    return vectorMemory[(unit.integers[integer] + static_cast<std::uint32_t>(offset)) % kVectorMemorySize];
}

void ChangeInteger(Unit& unit, int number, int change) {
    if (number != 0) {
        unit.integers[number] = (unit.integers[number] + static_cast<std::uint32_t>(change)) & 0xFFFF;
    }
}

void Load(Unit& unit, const Operation& operation) {
    Write(unit.registers[operation.target], MemoryAt(unit, operation.first, operation.value), operation.fields);
}

void LoadAndIncrease(Unit& unit, const Operation& operation) {
    Write(unit.registers[operation.target], MemoryAt(unit, operation.first, 0), operation.fields);
    ChangeInteger(unit, operation.first, 1);
}

void DecreaseAndLoad(Unit& unit, const Operation& operation) {
    ChangeInteger(unit, operation.first, -1);
    Write(unit.registers[operation.target], MemoryAt(unit, operation.first, 0), operation.fields);
}

void Store(Unit& unit, const Operation& operation) {
    Write(MemoryAt(unit, operation.second, operation.value), unit.registers[operation.first], operation.fields);
}

void StoreAndIncrease(Unit& unit, const Operation& operation) {
    Write(MemoryAt(unit, operation.second, 0), unit.registers[operation.first], operation.fields);
    ChangeInteger(unit, operation.second, 1);
}

void DecreaseAndStore(Unit& unit, const Operation& operation) {
    ChangeInteger(unit, operation.second, -1);
    Write(MemoryAt(unit, operation.second, 0), unit.registers[operation.first], operation.fields);
}

// The next ones take one field, by its number.
void LoadInteger(Unit& unit, const Operation& operation) {
    unit.integers[operation.target] = MemoryAt(unit, operation.first, operation.value).field[operation.fields] & 0xFFFF;
}

void StoreInteger(Unit& unit, const Operation& operation) {
    const std::uint32_t value = unit.integers[operation.second];
    Write(MemoryAt(unit, operation.first, operation.value), {{value, value, value, value}}, operation.fields);
}

void MoveToInteger(Unit& unit, const Operation& operation) {
    unit.integers[operation.target] = unit.registers[operation.first].field[operation.fields] & 0xFFFF;
}

void MoveFromInteger(Unit& unit, const Operation& operation) {
    const auto value = static_cast<std::uint32_t>(static_cast<std::int16_t>(unit.integers[operation.first]));
    Write(unit.registers[operation.target], {{value, value, value, value}}, operation.fields);
}

void AddValue(Unit& unit, const Operation& operation) {
    unit.integers[operation.target] =
        (unit.integers[operation.first] + static_cast<std::uint32_t>(operation.value)) & 0xFFFF;
}

void AddIntegers(Unit& unit, const Operation& operation) {
    unit.integers[operation.target] = (unit.integers[operation.first] + unit.integers[operation.second]) & 0xFFFF;
}

void SubtractIntegers(Unit& unit, const Operation& operation) {
    unit.integers[operation.target] = (unit.integers[operation.first] - unit.integers[operation.second]) & 0xFFFF;
}

void AndIntegers(Unit& unit, const Operation& operation) {
    unit.integers[operation.target] = unit.integers[operation.first] & unit.integers[operation.second];
}

void OrIntegers(Unit& unit, const Operation& operation) {
    unit.integers[operation.target] = unit.integers[operation.first] | unit.integers[operation.second];
}

void GetTop(Unit& unit, const Operation& operation) {
    unit.integers[operation.target] = static_cast<std::uint32_t>(operation.value != 0 ? unit.itop : unit.top);
}

void SetQuotient(Unit& unit, std::uint32_t value) {
    unit.quotients[0] = unit.quotients[1];
    unit.quotients[1] = value;
}

// A division names a field of each register, in the lowest four bits of its value.
std::uint32_t FirstField(const Unit& unit, const Operation& operation) {
    return unit.registers[operation.first].field[operation.value & 3];
}

std::uint32_t SecondField(const Unit& unit, const Operation& operation) {
    return unit.registers[operation.second].field[operation.value >> 2 & 3];
}

void DivideFields(Unit& unit, const Operation& operation) {
    SetQuotient(unit, Divide(FirstField(unit, operation), SecondField(unit, operation)));
}

void SquareRootOfField(Unit& unit, const Operation& operation) {
    SetQuotient(unit, SquareRoot(SecondField(unit, operation)));
}

void DivideBySquareRoot(Unit& unit, const Operation& operation) {
    SetQuotient(unit, Divide(FirstField(unit, operation), SquareRoot(SecondField(unit, operation))));
}

// The slow functions, by their instructions' numbers. The console works out sines, angles and powers with short series,
// which are a little less exact than these.
enum Function {
    kSumOfSquares = 0x70,
    kOneOverSumOfSquares = 0x71,
    kLength = 0x72,
    kOneOverLength = 0x73,
    kAngleXy = 0x74,
    kAngleXz = 0x75,
    kSum = 0x76,
    kRoot = 0x78,
    kOneOverRoot = 0x79,
    kOneOver = 0x7A,
    kSine = 0x7C,
    kAngle = 0x7D,
    kExponential = 0x7E,
};

void RunFunction(Unit& unit, const Operation& operation) {
    const Vector v = ForEach(unit.registers[operation.first], Clean);
    const std::uint32_t one = v.field[operation.fields];
    const auto sum = [](std::uint32_t a, std::uint32_t b) { return WithoutSmall(Add(a, b)); };
    const auto squares = [&] {
        const Vector square = ForEach(v, [](std::uint32_t bits) { return WithoutSmall(Multiply(bits, bits)); });
        return sum(sum(square.field[0], square.field[1]), square.field[2]);
    };
    const auto slow = [](double (*function)(double), std::uint32_t bits) {
        return Clean(BitsOf(static_cast<float>(function(NumberOf(bits)))));
    };
    std::uint32_t result = 0;
    switch (operation.value) {
    case kSumOfSquares:
        result = squares();
        break;
    case kOneOverSumOfSquares:
        result = Divide(kOne, squares());
        break;
    case kLength:
        result = SquareRoot(squares());
        break;
    case kOneOverLength:
        result = Divide(kOne, SquareRoot(squares()));
        break;
    case kSum:
        result = sum(sum(v.field[0], v.field[1]), sum(v.field[2], v.field[3]));
        break;
    case kRoot:
        result = SquareRoot(one);
        break;
    case kOneOverRoot:
        result = Divide(kOne, SquareRoot(one));
        break;
    case kOneOver:
        result = Divide(kOne, one);
        break;
    case kSine:
        result = slow(std::sin, one);
        break;
    case kAngle:
        result = slow(std::atan, one);
        break;
    case kAngleXy:
        result = slow(std::atan, Divide(v.field[1], v.field[0]));
        break;
    case kAngleXz:
        result = slow(std::atan, Divide(v.field[2], v.field[0]));
        break;
    default:
        result = slow(std::exp, one ^ kSign);
        break;
    }
    unit.functions[0] = unit.functions[1];
    unit.functions[1] = result;
}

void GetFunction(Unit& unit, const Operation& operation) {
    const std::uint32_t value = unit.functions[operation.value];
    Write(unit.registers[operation.target], {{value, value, value, value}}, operation.fields);
}

// The random numbers: 23 bits that shift, with a new one from two of them. As a number, they're from 1 to 2.
void StartRandom(Unit& unit, const Operation& operation) {
    unit.random = kOne | (unit.registers[operation.first].field[operation.fields] & kFraction);
}

void ChangeRandom(Unit& unit, const Operation& operation) {
    unit.random = kOne | ((unit.random ^ unit.registers[operation.first].field[operation.fields]) & kFraction);
}

void GetRandom(Unit& unit, const Operation& operation) {
    if (operation.value != 0) {
        const std::uint32_t bit = (unit.random >> 4 ^ unit.random >> 22) & 1;
        unit.random = kOne | ((unit.random << 1 | bit) & kFraction);
    }
    Write(unit.registers[operation.target], {{unit.random, unit.random, unit.random, unit.random}}, operation.fields);
}

// The flags of a result, by how many results ago it was: 4 bits each for too large, too small, below 0 and 0, with x in
// the highest. What is far too small only counts as 0, because nothing of it is left.
std::uint32_t FlagsOf(const Unit& unit, int ago) {
    const unsigned int place = (unit.resultCount - static_cast<unsigned int>(ago)) % kResultsKept;
    std::uint32_t flags = 0;
    for (int i = 0; i < 4; i++) {
        if ((unit.resultFields[place] >> i & 1) == 0) {
            continue;
        }
        const std::uint32_t bits = unit.results[place].field[i];
        const bool isZero = (bits & kExponent) == 0;
        flags |= (isZero ? 0x0008u : 0) >> i;
        flags |= ((bits & kSign) != 0 ? 0x0080u : 0) >> i;
        flags |= (isZero && (bits & kFraction) != 0 ? 0x0800u : 0) >> i;
        flags |= ((bits & ~kSign) == kLargest ? 0x8000u : 0) >> i;
    }
    return flags;
}

void AndFlags(Unit& unit, const Operation& operation) {
    unit.integers[operation.target] = FlagsOf(unit, operation.value) & unit.integers[operation.first];
}

void OrFlags(Unit& unit, const Operation& operation) {
    unit.integers[operation.target] = FlagsOf(unit, operation.value) | unit.integers[operation.first];
}

void CompareFlags(Unit& unit, const Operation& operation) {
    unit.integers[operation.target] = FlagsOf(unit, operation.value) == unit.integers[operation.first] ? 1 : 0;
}

// The clipping flags. How many times ago is where other instructions have their fields.
std::uint32_t ClipsOf(const Unit& unit, const Operation& operation) {
    return unit.clips[(unit.clipCount - operation.fields) % kResultsKept];
}

void SetClips(Unit& unit, const Operation& operation) {
    AddClip(unit, static_cast<std::uint32_t>(operation.value));
}

void AndClips(Unit& unit, const Operation& operation) {
    unit.integers[operation.target] = (ClipsOf(unit, operation) & static_cast<std::uint32_t>(operation.value)) != 0;
}

void OrClips(Unit& unit, const Operation& operation) {
    unit.integers[operation.target] =
        (ClipsOf(unit, operation) | static_cast<std::uint32_t>(operation.value)) == 0xFFFFFF;
}

void CompareClips(Unit& unit, const Operation& operation) {
    unit.integers[operation.target] = ClipsOf(unit, operation) == static_cast<std::uint32_t>(operation.value);
}

void GetClips(Unit& unit, const Operation& operation) {
    unit.integers[operation.target] = ClipsOf(unit, operation) & 0xFFF;
}

// Jumps, which happen at the end of their block. The value has where to, and above that where to come back to.
void JumpIf(Unit& unit, const Operation& operation, bool condition) {
    if (condition) {
        unit.isJumping = true;
        unit.destination = operation.value & 0xFFFF;
    }
}

int Signed(const Unit& unit, const Operation& operation) {
    return static_cast<std::int16_t>(unit.integers[operation.first]);
}

void Jump(Unit& unit, const Operation& operation) {
    JumpIf(unit, operation, true);
    unit.integers[operation.target] = static_cast<std::uint32_t>(operation.value >> 16);
}

void JumpToInteger(Unit& unit, const Operation& operation) {
    unit.isJumping = true;
    unit.destination = static_cast<int>(unit.integers[operation.first] % kProgramMemorySize);
    unit.integers[operation.target] = static_cast<std::uint32_t>(operation.value >> 16);
}

void JumpIfSame(Unit& unit, const Operation& operation) {
    JumpIf(unit, operation, unit.integers[operation.first] == unit.integers[operation.second]);
}

void JumpIfDifferent(Unit& unit, const Operation& operation) {
    JumpIf(unit, operation, unit.integers[operation.first] != unit.integers[operation.second]);
}

void JumpIfBelow(Unit& unit, const Operation& operation) {
    JumpIf(unit, operation, Signed(unit, operation) < 0);
}

void JumpIfAbove(Unit& unit, const Operation& operation) {
    JumpIf(unit, operation, Signed(unit, operation) > 0);
}

void JumpIfNotAbove(Unit& unit, const Operation& operation) {
    JumpIf(unit, operation, Signed(unit, operation) <= 0);
}

void JumpIfNotBelow(Unit& unit, const Operation& operation) {
    JumpIf(unit, operation, Signed(unit, operation) >= 0);
}

// Drawing must not notice how the processor rounds in between.
void SendToChip(Unit& unit, const Operation& operation) {
    std::fesetround(unit.rounding);
    SendVectorPacket(static_cast<int>(unit.integers[operation.first] % kVectorMemorySize));
    std::fesetround(FE_TOWARDZERO);
}

// Fields of any of the 32 registers, with 4 bits for each register. Register 0 never changes, so it doesn't count.
struct Fields {
    std::uint64_t bits[2] = {};

    Fields() = default;
    Fields(int number, int fields) {
        if (number != 0) {
            bits[number / 16] = static_cast<std::uint64_t>(fields) << (number % 16 * 4);
        }
    }
    bool operator==(const Fields&) const = default;
    Fields operator|(const Fields& other) const {
        Fields both;
        both.bits[0] = bits[0] | other.bits[0];
        both.bits[1] = bits[1] | other.bits[1];
        return both;
    }
    bool Overlaps(const Fields& other) const {
        return ((bits[0] & other.bits[0]) | (bits[1] & other.bits[1])) != 0;
    }
};

// One instruction, and what matters for its timing.
struct Instruction {
    Operation operation = {}; // runs nothing if the instruction does nothing
    Fields reads, writes;
    std::uint32_t integersRead = 0;   // one bit for each
    std::uint32_t integersLoaded = 0; // from memory, which takes longer than calculating them
    bool setsFlags = false, setsClips = false, readsFlags = false, readsClips = false;
    bool readsQuotient = false, readsFunction = false;
    bool waitsForQuotient = false, waitsForFunction = false;
    int quotientTime = 0, functionTime = 0; // cycles until its result arrives
    bool isJump = false;
};

int FieldsIn(std::uint32_t code) {
    return static_cast<int>((code >> 24 & 1) | (code >> 22 & 2) | (code >> 20 & 4) | (code >> 18 & 8));
}

int TargetFor(int number) {
    return number != 0 ? number : kNowhere;
}

int IntegerTargetFor(int number) {
    return number != 0 ? number : kNowhereInteger;
}

using Run = void (*)(Unit&, const Operation&);

template <Kind kind>
constexpr Run kCalculations[4] = {Calculate<kind, kEachField>, Calculate<kind, kOneField>, Calculate<kind, kNumber>,
                                  Calculate<kind, kQuotient>};

Run CalculationFor(Kind kind, Source source) {
    switch (kind) {
    case kAdd:
        return kCalculations<kAdd>[source];
    case kSubtract:
        return kCalculations<kSubtract>[source];
    case kMultiply:
        return kCalculations<kMultiply>[source];
    case kMultiplyAdd:
        return kCalculations<kMultiplyAdd>[source];
    case kMultiplySubtract:
        return kCalculations<kMultiplySubtract>[source];
    case kMaximum:
        return kCalculations<kMaximum>[source];
    default:
        return kCalculations<kMinimum>[source];
    }
}

Instruction DecodeUpper(std::uint32_t code) {
    Instruction result;
    Operation& operation = result.operation;
    // Two tables of 48. The second one's instructions write to the accumulator, apart from a few.
    const bool isSecond = (code & 0x3C) == 0x3C;
    const int number = static_cast<int>(isSecond ? (code >> 4 & 0x7C) | (code & 3) : code & 0x3F);
    const int target = static_cast<int>(code >> 6 & 31);
    const int first = static_cast<int>(code >> 11 & 31), second = static_cast<int>(code >> 16 & 31);
    const int fields = FieldsIn(code);
    operation.first = static_cast<std::uint8_t>(first);
    operation.second = static_cast<std::uint8_t>(second);
    operation.fields = static_cast<std::uint8_t>(fields);
    operation.target = static_cast<std::uint8_t>(isSecond ? kAccumulator : TargetFor(target));

    const auto calculate = [&](Kind kind, Source source) {
        operation.run = CalculationFor(kind, source);
        result.reads = Fields(first, fields);
        if (source == kEachField) {
            result.reads = result.reads | Fields(second, fields);
        } else if (source == kOneField) {
            operation.value = number & 3;
            result.reads = result.reads | Fields(second, 1 << (number & 3));
        }
        result.readsQuotient = source == kQuotient;
        result.setsFlags = kind != kMaximum && kind != kMinimum;
        if (!isSecond) {
            result.writes = Fields(target, fields);
        }
    };
    // These read the first register and write the second.
    const auto convert = [&](Run run, int value) {
        operation.run = second != 0 ? run : nullptr;
        operation.value = value;
        operation.target = static_cast<std::uint8_t>(TargetFor(second));
        result.reads = Fields(first, fields);
        result.writes = Fields(second, fields);
    };

    constexpr Kind kFours[] = {kAdd, kSubtract, kMultiplyAdd, kMultiplySubtract};
    constexpr int kPoints[] = {0, 4, 12, 15};
    if (number < 16) {
        calculate(kFours[number / 4], kOneField);
    } else if (number < 24 && !isSecond) {
        calculate(number < 20 ? kMaximum : kMinimum, kOneField);
    } else if (number < 24) {
        convert(number < 20 ? FromWhole : ToWhole, kPoints[number & 3]);
    } else if (number < 28) {
        calculate(kMultiply, kOneField);
    } else if (number == 28 || number == 30) {
        calculate(kMultiply, number == 28 ? kQuotient : kNumber);
    } else if ((number == 29 || number == 31) && !isSecond) {
        calculate(number == 29 ? kMaximum : kMinimum, kNumber);
    } else if (number == 29) {
        convert(Absolute, 0);
    } else if (number == 31) {
        operation.run = Clip;
        result.reads = Fields(first, kXyz) | Fields(second, kW);
        result.setsClips = true;
    } else if (number < 40) {
        const Kind kinds[] = {number < 36 ? kAdd : kSubtract, number < 36 ? kMultiplyAdd : kMultiplySubtract};
        calculate(kinds[number & 1], (number & 2) != 0 ? kNumber : kQuotient);
    } else if (number == 46) {
        operation.run = isSecond ? MultiplyOuter : SubtractOuter;
        operation.fields = kXyz;
        result.reads = Fields(first, kXyz) | Fields(second, kXyz);
        result.writes = isSecond ? Fields() : Fields(target, kXyz);
        result.setsFlags = true;
    } else if (number == 40 || number == 41 || number == 42 || number == 44 || number == 45) {
        constexpr Kind kKinds[] = {kAdd, kMultiplyAdd, kMultiply, kMaximum, kSubtract, kMultiplySubtract};
        calculate(kKinds[number - 40], kEachField);
    } else if ((number == 43 || number == 47) && !isSecond) {
        calculate(number == 43 ? kMaximum : kMinimum, kEachField);
    } else if (number != 47) {
        LogUnsupported("an unknown instruction of the vector unit");
    }
    return result;
}

// The address of a pair is where jumps are counted from.
Instruction DecodeLower(std::uint32_t code, int address) {
    Instruction result;
    Operation& operation = result.operation;
    const int number = static_cast<int>(code >> 25);
    // Three places for a register's number. Integers use the lower 4 bits.
    const int a = static_cast<int>(code >> 11 & 31), b = static_cast<int>(code >> 16 & 31);
    const int c = static_cast<int>(code >> 6 & 31);
    const int ia = a & 15, ib = b & 15, ic = c & 15;
    const int fields = FieldsIn(code);
    const int oneField = fields != 0 ? std::countr_zero(static_cast<unsigned int>(fields)) : 0;
    const int fieldA = static_cast<int>(code >> 21 & 3), fieldB = static_cast<int>(code >> 23 & 3);
    const int offset = static_cast<int>(code & 0x7FF) - static_cast<int>(code & 0x400) * 2;
    const int destination = (address + 1 + offset + kProgramMemorySize) % kProgramMemorySize;
    const int back = (address + 2) % kProgramMemorySize;

    const auto set = [&](Run run, int target, int first, int second, int withFields, int value) {
        operation = {run,
                     static_cast<std::uint8_t>(target),
                     static_cast<std::uint8_t>(first),
                     static_cast<std::uint8_t>(second),
                     static_cast<std::uint8_t>(withFields),
                     value};
    };
    const auto readIntegers = [&](int first, int second = 0) { result.integersRead = 1u << first | 1u << second; };
    // From integers to an integer.
    const auto count = [&](Run run, int target, int first, int second, int value) {
        set(target != 0 ? run : nullptr, target, first, second, 0, value);
        readIntegers(first, second);
    };
    const auto load = [&](Run run, bool changesInteger) {
        set(b != 0 || changesInteger ? run : nullptr, TargetFor(b), ia, 0, fields, offset);
        readIntegers(ia);
        result.writes = Fields(b, fields);
    };
    const auto store = [&](Run run) {
        set(run, 0, a, ib, fields, offset);
        readIntegers(ib);
        result.reads = Fields(a, fields);
    };
    const auto loadInteger = [&](int value) {
        set(ib != 0 ? LoadInteger : nullptr, ib, ia, 0, oneField, value);
        readIntegers(ia);
        result.integersLoaded = 1u << ib & ~1u;
    };
    const auto storeInteger = [&](int value) {
        set(StoreInteger, 0, ia, ib, fields, value);
        readIntegers(ia, ib);
    };
    const auto readFlags = [&](Run run) {
        set(ib != 0 ? run : nullptr, ib, ia, 0, 0, 0);
        readIntegers(ia);
        result.readsFlags = true;
    };
    const auto readClips = [&](Run run, int target) {
        set(target != 0 ? run : nullptr, target, 0, 0, 0, static_cast<int>(code & 0xFFFFFF));
        result.readsClips = true;
    };
    const auto jump = [&](Run run, int target, int first, int second) {
        set(run, IntegerTargetFor(target), first, second, 0, destination | back << 16);
        readIntegers(first, second);
        result.isJump = true;
    };
    const auto divide = [&](Run run, int time, bool hasFirst, bool hasSecond) {
        set(run, 0, a, b, 0, fieldA | fieldB << 2);
        result.reads = (hasFirst ? Fields(a, 1 << fieldA) : Fields()) | (hasSecond ? Fields(b, 1 << fieldB) : Fields());
        result.quotientTime = time;
        result.waitsForQuotient = true;
    };
    const auto runFunction = [&](int which, int time, int withFields) {
        set(RunFunction, 0, a, 0, fieldA, which);
        result.reads = Fields(a, withFields != 0 ? withFields : 1 << fieldA);
        result.functionTime = time;
        result.waitsForFunction = true;
    };
    const auto writeFields = [&](Run run, int first, int value) {
        set(b != 0 ? run : nullptr, TargetFor(b), first, 0, fields, value);
        result.writes = Fields(b, fields);
    };

    switch (number) {
    case 0x00:
        load(Load, false);
        break;
    case 0x01:
        store(Store);
        break;
    case 0x04:
        loadInteger(offset);
        break;
    case 0x05:
        storeInteger(offset);
        break;
    case 0x08:
    case 0x09: {
        const int value = static_cast<int>((code >> 10 & 0x7800) | (code & 0x7FF));
        count(AddValue, ib, ia, 0, number == 0x08 ? value : -value);
        break;
    }
    case 0x10:
        readClips(CompareClips, 1);
        break;
    case 0x11:
        set(SetClips, 0, 0, 0, 0, static_cast<int>(code & 0xFFFFFF));
        result.setsClips = true;
        break;
    case 0x12:
        readClips(AndClips, 1);
        break;
    case 0x13:
        readClips(OrClips, 1);
        break;
    case 0x14: // about the status flags, which collect what the other flags say
    case 0x16:
    case 0x17:
        LogUnsupported("the status flags of the vector unit");
        count(AddValue, ib, 0, 0, 0);
        break;
    case 0x15:
        LogUnsupported("the status flags of the vector unit");
        break;
    case 0x18:
        readFlags(CompareFlags);
        break;
    case 0x1A:
        readFlags(AndFlags);
        break;
    case 0x1B:
        readFlags(OrFlags);
        break;
    case 0x1C:
        readClips(GetClips, ib);
        break;
    case 0x20:
        jump(Jump, 0, 0, 0);
        break;
    case 0x21:
        jump(Jump, ib, 0, 0);
        break;
    case 0x24:
        jump(JumpToInteger, 0, ia, 0);
        break;
    case 0x25:
        jump(JumpToInteger, ib, ia, 0);
        break;
    case 0x28:
        jump(JumpIfSame, 0, ia, ib);
        break;
    case 0x29:
        jump(JumpIfDifferent, 0, ia, ib);
        break;
    case 0x2C:
        jump(JumpIfBelow, 0, ia, 0);
        break;
    case 0x2D:
        jump(JumpIfAbove, 0, ia, 0);
        break;
    case 0x2E:
        jump(JumpIfNotAbove, 0, ia, 0);
        break;
    case 0x2F:
        jump(JumpIfNotBelow, 0, ia, 0);
        break;
    case 0x40: {
        if ((code & 0x3C) != 0x3C) {
            switch (code & 0x3F) {
            case 0x30:
                count(AddIntegers, ic, ia, ib, 0);
                break;
            case 0x31:
                count(SubtractIntegers, ic, ia, ib, 0);
                break;
            case 0x32:
                count(AddValue, ib, ia, 0, c - (c & 16) * 2);
                break;
            case 0x34:
                count(AndIntegers, ic, ia, ib, 0);
                break;
            case 0x35:
                count(OrIntegers, ic, ia, ib, 0);
                break;
            default:
                LogUnsupported("an unknown instruction of the vector unit");
                break;
            }
            break;
        }
        const int which = static_cast<int>((code >> 4 & 0x7C) | (code & 3));
        switch (which) {
        case 0x30:
            writeFields(MoveFields, a, 0);
            result.reads = Fields(a, fields);
            break;
        case 0x31:
            writeFields(RotateFields, a, 0);
            result.reads = Fields(a, (fields << 1 | fields >> 3) & kXyzw);
            break;
        case 0x34:
            load(LoadAndIncrease, true);
            break;
        case 0x35:
            store(StoreAndIncrease);
            break;
        case 0x36:
            load(DecreaseAndLoad, true);
            break;
        case 0x37:
            store(DecreaseAndStore);
            break;
        case 0x38:
            divide(DivideFields, 7, true, true);
            break;
        case 0x39:
            divide(SquareRootOfField, 7, false, true);
            break;
        case 0x3A:
            divide(DivideBySquareRoot, 13, true, true);
            break;
        case 0x3B:
            result.waitsForQuotient = true;
            break;
        case 0x3C:
            set(ib != 0 ? MoveToInteger : nullptr, ib, a, 0, fieldA, 0);
            result.reads = Fields(a, 1 << fieldA);
            break;
        case 0x3D:
            writeFields(MoveFromInteger, ia, 0);
            readIntegers(ia);
            break;
        case 0x3E:
            loadInteger(0);
            break;
        case 0x3F:
            storeInteger(0);
            break;
        case 0x40:
        case 0x41:
            // The next number counts even if nothing takes it.
            writeFields(GetRandom, 0, which == 0x40 ? 1 : 0);
            operation.run = GetRandom;
            break;
        case 0x42:
        case 0x43:
            set(which == 0x42 ? StartRandom : ChangeRandom, 0, a, 0, fieldA, 0);
            result.reads = Fields(a, 1 << fieldA);
            break;
        case 0x64:
            writeFields(GetFunction, 0, 0);
            result.readsFunction = true;
            break;
        case 0x68:
        case 0x69:
            count(GetTop, ib, 0, 0, which == 0x69 ? 1 : 0);
            break;
        case 0x6C:
            set(SendToChip, 0, ia, 0, 0, 0);
            readIntegers(ia);
            break;
        case kSumOfSquares:
            runFunction(which, 11, kXyz);
            break;
        case kOneOverSumOfSquares:
        case kLength:
            runFunction(which, 18, kXyz);
            break;
        case kOneOverLength:
            runFunction(which, 24, kXyz);
            break;
        case kAngleXy:
            runFunction(which, 54, kX | kY);
            break;
        case kAngleXz:
            runFunction(which, 54, kX | kZ);
            break;
        case kSum:
            runFunction(which, 12, kXyzw);
            break;
        case kRoot:
        case kOneOver:
            runFunction(which, 12, 0);
            break;
        case kOneOverRoot:
            runFunction(which, 18, 0);
            break;
        case kSine:
            runFunction(which, 29, 0);
            break;
        case kAngle:
            runFunction(which, 54, 0);
            break;
        case kExponential:
            runFunction(which, 44, 0);
            break;
        case 0x7B:
            result.waitsForFunction = true;
            break;
        default:
            LogUnsupported("an unknown instruction of the vector unit");
            break;
        }
        break;
    }
    default:
        LogUnsupported("an unknown instruction of the vector unit");
        break;
    }
    return result;
}

// What earlier pairs have under way when one could start.
struct Timing {
    // For each of the last three cycles, the latest first: what it writes to registers, and how
    // often it sets flags.
    Fields writes[3];
    std::uint32_t integersLoaded[3] = {};
    int flags[3] = {}, clips[3] = {};
    // Cycles until the last quotient and the last function's result arrive.
    int quotient = 0, function = 0;
    // The program ends after one more pair.
    bool isEnding = false;

    bool operator==(const Timing&) const = default;

    void Pass(int cycles) {
        for (; cycles > 0; cycles--) {
            for (int i = 2; i > 0; i--) {
                writes[i] = writes[i - 1];
                integersLoaded[i] = integersLoaded[i - 1];
                flags[i] = flags[i - 1];
                clips[i] = clips[i - 1];
            }
            writes[0] = {};
            integersLoaded[0] = 0;
            flags[0] = clips[0] = 0;
            quotient = std::max(quotient - 1, 0);
            function = std::max(function - 1, 0);
        }
    }

    // How long a pair has to wait for registers.
    int WaitFor(const Fields& reads, std::uint32_t integersRead) const {
        for (int i = 0; i < 3; i++) {
            if (writes[i].Overlaps(reads) || (integersLoaded[i] & integersRead) != 0) {
                return 3 - i;
            }
        }
        return 0;
    }
};

// Which of the last results a pair sees the flags of, counting from 1 for the latest.
int Ago(const int (&late)[3]) {
    return 1 + late[0] + late[1] + late[2];
}

struct Block {
    int start = 0;
    std::vector<std::uint64_t> pairs; // the instructions that it was made from
    Timing before, after;
    std::vector<Operation> operations;
    bool isLast = false; // of its program

    std::uint32_t version = 0; // of the program memory that it was last compared with
    // The blocks that came after it, without and with a jump.
    struct {
        int address = -1;
        std::uint32_t version = 0;
        Block* block = nullptr;
    } following[2];
};

std::uint64_t program[kProgramMemorySize];
std::uint32_t programVersion;

// Blocks stay when other instructions replace theirs, because programs often take turns.
constexpr std::size_t kMostBlocks = 16384;
constexpr int kLongestBlock = 256;
std::deque<Block> blocks;
std::vector<Block*> blocksAt[kProgramMemorySize];

void AddOperation(Block& block, const Operation& operation) {
    if (operation.run) {
        block.operations.push_back(operation);
    }
}

// Adds a pair in an order where neither instruction sees what the other one does.
void AddPair(Block& block, const Timing& timing, Instruction& upper, Instruction& lower) {
    if (upper.readsQuotient) {
        upper.operation.value = timing.quotient > 0 ? 0 : 1;
    }
    if (lower.readsFunction) {
        lower.operation.value = timing.function > 0 ? 0 : 1;
    }
    if (lower.readsFlags) {
        lower.operation.value = Ago(timing.flags) + upper.setsFlags;
    }
    if (lower.readsClips) {
        lower.operation.fields = static_cast<std::uint8_t>(Ago(timing.clips) + upper.setsClips);
    }
    // Where both write the same register, the upper one counts.
    if (upper.writes != Fields() && lower.writes != Fields() && upper.operation.target == lower.operation.target) {
        lower.operation.target = kNowhere;
    }

    const bool lowerReads = lower.reads.Overlaps(upper.writes);
    const bool upperReads = upper.reads.Overlaps(lower.writes) || (upper.readsQuotient && lower.quotientTime != 0);
    if (lowerReads && upperReads) {
        const std::uint8_t changed = upper.operation.target;
        AddOperation(block, {Save, 0, changed, 0, 0, 0});
        if (lower.operation.first == changed) {
            lower.operation.first = kSaved;
        }
        if (lower.operation.second == changed) {
            lower.operation.second = kSaved;
        }
    }
    const bool isLowerFirst = lowerReads && !upperReads;
    AddOperation(block, isLowerFirst ? lower.operation : upper.operation);
    AddOperation(block, isLowerFirst ? upper.operation : lower.operation);
}

void MakeBlock(Block& block, int start, const Timing& before) {
    block.start = start;
    block.before = before;
    Timing timing = before;
    block.isLast = before.isEnding;
    timing.isEnding = false;
    int left = before.isEnding ? 1 : kLongestBlock;
    bool isAfterJump = false;
    while (left > 0) {
        const int address = (start + static_cast<int>(block.pairs.size())) % kProgramMemorySize;
        const std::uint64_t pair = program[address];
        block.pairs.push_back(pair);
        left--;

        // The highest bit makes the lower instruction a value for the I register, and the next one ends the program
        // after one more pair. The three after those are for debugging and for vector unit 0.
        const auto upperCode = static_cast<std::uint32_t>(pair >> 32), lowerCode = static_cast<std::uint32_t>(pair);
        Instruction upper = DecodeUpper(upperCode);
        Instruction lower;
        if ((upperCode >> 31 & 1) != 0) {
            lower.operation = {SetNumber, 0, 0, 0, 0, static_cast<std::int32_t>(lowerCode)};
        } else {
            lower = DecodeLower(lowerCode, address);
        }

        timing.Pass(timing.WaitFor(upper.reads | lower.reads, lower.integersRead));
        if (lower.waitsForQuotient) {
            timing.Pass(timing.quotient);
        }
        if (lower.waitsForFunction) {
            // This one goes on a cycle before the result is there.
            timing.Pass(timing.function - 1);
        }
        AddPair(block, timing, upper, lower);
        if (lower.quotientTime != 0) {
            timing.quotient = lower.quotientTime;
        }
        if (lower.functionTime != 0) {
            timing.function = lower.functionTime;
        }
        timing.Pass(1);
        timing.writes[0] = upper.writes | lower.writes;
        timing.integersLoaded[0] = lower.integersLoaded;
        timing.flags[0] = upper.setsFlags;
        timing.clips[0] = upper.setsClips + lower.setsClips;

        if (lower.isJump) {
            if (isAfterJump) {
                LogUnsupported("a jump right after another one in a program of the vector unit");
            } else if (!block.isLast) {
                left = 1;
            }
        }
        if ((upperCode >> 30 & 1) != 0 && !block.isLast) {
            if (isAfterJump) {
                timing.isEnding = true;
            } else {
                block.isLast = true;
                left = 1;
            }
        }
        isAfterJump = lower.isJump;
    }
    block.after = timing;
}

bool IsCurrent(Block& block) {
    if (block.version != programVersion) {
        for (std::size_t i = 0; i < block.pairs.size(); i++) {
            if (block.pairs[i] != program[(static_cast<std::size_t>(block.start) + i) % kProgramMemorySize]) {
                return false;
            }
        }
        block.version = programVersion;
    }
    return true;
}

Block* FindBlock(int address, const Timing& before) {
    for (Block* block : blocksAt[address]) {
        if (block->before == before && IsCurrent(*block)) {
            return block;
        }
    }
    Block& block = blocks.emplace_back();
    MakeBlock(block, address, before);
    block.version = programVersion;
    blocksAt[address].push_back(&block);
    return &block;
}

void ForgetBlocks() {
    blocks.clear();
    for (std::vector<Block*>& at : blocksAt) {
        at.clear();
    }
}

} // namespace

void WriteProgram(int address, const unsigned char* pairs, int count) {
    bool isChanged = false;
    for (int i = 0; i < count; i++) {
        std::uint64_t pair;
        std::memcpy(&pair, pairs + i * 8, sizeof(pair));
        std::uint64_t& place = program[(address + i) % kProgramMemorySize];
        isChanged = isChanged || place != pair;
        place = pair;
    }
    programVersion += isChanged ? 1 : 0;
}

bool RunProgram(int address, int top, int itop) {
    // About a tenth of a second on the console.
    constexpr int kMostPairs = 30'000'000;
    if (blocks.size() > kMostBlocks) {
        ForgetBlocks();
    }
    unit.registers[0] = {{0, 0, 0, kOne}};
    unit.top = top;
    unit.itop = itop;
    unit.rounding = std::fegetround();
    std::fesetround(FE_TOWARDZERO);
    // Everything from the last program has arrived.
    Block* block = FindBlock(address % kProgramMemorySize, {});
    int left = kMostPairs;
    while (true) {
        unit.isJumping = false;
        for (const Operation& operation : block->operations) {
            operation.run(unit, operation);
        }
        const int length = static_cast<int>(block->pairs.size());
        unit.next = unit.isJumping ? unit.destination : (block->start + length) % kProgramMemorySize;
        left -= length;
        if (block->isLast || left <= 0) {
            break;
        }
        auto& following = block->following[unit.isJumping];
        if (following.address != unit.next || following.version != programVersion) {
            following = {unit.next, programVersion, FindBlock(unit.next, block->after)};
        }
        block = following.block;
    }
    std::fesetround(unit.rounding);
    if (left <= 0) {
        SDL_LogError(SDL_LOG_CATEGORY_VIDEO, "Graphics: a program of the vector unit doesn't end");
        return false;
    }
    return true;
}

bool ContinueProgram(int top, int itop) {
    return RunProgram(unit.next, top, itop);
}

void ResetVectorUnit() {
    unit = {};
    std::memset(vectorMemory, 0, sizeof(vectorMemory));
    std::memset(program, 0, sizeof(program));
    programVersion++;
}

} // namespace Ps2Host
