// Writes programs for vector unit 1, one instruction at a time. A pair is an upper and a lower instruction.
#ifndef ASSEMBLER_H
#define ASSEMBLER_H

#include <cstdint>
#include <cstring>
#include <vector>

namespace Assembler {

using Code = std::uint32_t;

struct Pair {
    Code upper, lower;
};

// Fields, where the codes have them.
constexpr Code kX = 1 << 24, kY = 1 << 23, kZ = 1 << 22, kW = 1 << 21;
constexpr Code kXyz = kX | kY | kZ, kXyzw = kXyz | kW;

// Upper instructions by their numbers in the two tables. Those in the second one write to the accumulator, or to the
// register that is in the place of the second one read.
constexpr Code Upper(Code number, Code fields, Code target, Code first, Code second = 0) {
    return fields | second << 16 | first << 11 | target << 6 | number;
}
constexpr Code Upper2(Code number, Code fields, Code first, Code second = 0) {
    return fields | second << 16 | first << 11 | number >> 2 << 6 | 0x3C | (number & 3);
}
constexpr Code kNop = Upper2(47, 0, 0);
constexpr Code kEnd = 1u << 30;       // the program ends after the next pair
constexpr Code kHasNumber = 1u << 31; // the lower instruction is a value for the I register

constexpr Code Add(Code fields, Code target, Code a, Code b) {
    return Upper(40, fields, target, a, b);
}
constexpr Code Subtract(Code fields, Code target, Code a, Code b) {
    return Upper(44, fields, target, a, b);
}
constexpr Code Multiply(Code fields, Code target, Code a, Code b) {
    return Upper(42, fields, target, a, b);
}
constexpr Code AddQuotient(Code fields, Code target, Code a) {
    return Upper(32, fields, target, a);
}
constexpr Code AddNumber(Code fields, Code target, Code a) {
    return Upper(34, fields, target, a);
}
constexpr Code ClipBy(Code point, Code limit) {
    return Upper2(31, kXyz, point, limit);
}

// Lower instructions: the ones with an offset or a value of 11 bits, and two more tables.
constexpr Code Lower(Code number, Code fields, Code b, Code a, int offset = 0) {
    return number << 25 | fields | b << 16 | a << 11 | (static_cast<Code>(offset) & 0x7FF);
}
constexpr Code Lower2(Code number, Code target, Code a, Code b) {
    return 0x40u << 25 | b << 16 | a << 11 | target << 6 | number;
}
constexpr Code Lower3(Code number, Code fields, Code b, Code a) {
    return 0x40u << 25 | fields | b << 16 | a << 11 | number >> 2 << 6 | 0x3C | (number & 3);
}
constexpr Code kNothing = Lower3(0x30, 0, 0, 0);

constexpr Code Load(Code fields, Code target, Code integer, int offset) {
    return Lower(0x00, fields, target, integer, offset);
}
constexpr Code Store(Code fields, Code source, Code integer, int offset) {
    return Lower(0x01, fields, integer, source, offset);
}
constexpr Code AddValue(Code target, Code integer, Code value) {
    return 0x08u << 25 | (value & 0x7800) << 10 | target << 16 | integer << 11 | (value & 0x7FF);
}
constexpr Code StoreInteger(Code fields, Code source, Code integer, int offset) {
    return Lower(0x05, fields, source, integer, offset);
}
constexpr Code Divide(Code a, Code fieldA, Code b, Code fieldB) {
    return Lower3(0x38, fieldA << 21 | fieldB << 23, b, a);
}
constexpr Code kWaitForQuotient = Lower3(0x3B, 0, 0, 0);
constexpr Code AndFlags(Code target, Code mask) {
    return Lower(0x1A, 0, target, mask);
}
constexpr Code GetClips(Code target) {
    return Lower(0x1C, 0, target, 0);
}
constexpr Code SendToChip(Code integer) {
    return Lower3(0x6C, 0, 0, integer);
}

inline Code BitsOf(float number) {
    Code bits;
    std::memcpy(&bits, &number, sizeof(bits));
    return bits;
}
inline Pair SetNumber(float number, Code upper = kNop) {
    return {upper | kHasNumber, BitsOf(number)};
}

// The last two pairs of a program.
inline std::vector<Pair> WithEnd(std::vector<Pair> pairs) {
    pairs.push_back({kNop | kEnd, kNothing});
    pairs.push_back({kNop, kNothing});
    return pairs;
}

// The words of a program as they are in memory: the lower instruction comes first.
inline std::vector<std::uint32_t> WordsOf(const std::vector<Pair>& pairs) {
    std::vector<std::uint32_t> words;
    for (const Pair& pair : pairs) {
        words.push_back(pair.lower);
        words.push_back(pair.upper);
    }
    return words;
}

} // namespace Assembler

#endif
