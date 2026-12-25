// Vector unit 1: a small processor that runs programs of up to 2048 pairs of instructions. They turn the data that VIF1
// puts in its memory into packets for the graphics chip, which is how most 3D drawing is done.
#ifndef PS2HOST_GRAPHICS_VECTOR_UNIT_H
#define PS2HOST_GRAPHICS_VECTOR_UNIT_H

#include <cstdint>

namespace Ps2Host {

// The bits of four numbers: x, y, z and w.
struct alignas(16) Vector {
    std::uint32_t field[4];
};

// Its memory for data. An address past the end starts over at 0.
constexpr int kVectorMemorySize = 1024;
extern Vector vectorMemory[kVectorMemorySize];

// Copies pairs of instructions, of 8 bytes each, to its memory for programs. That also starts over at 0 after the end.
constexpr int kProgramMemorySize = 2048;
void WriteProgram(int address, const unsigned char* pairs, int count);

// Runs a program from this pair on, to its end. It can read the two numbers: where VIF1 put its data, and one that a
// packet chooses. Returns false, after logging it, if the program doesn't end.
bool RunProgram(int address, int top, int itop);

// The same, from where the last program ended.
bool ContinueProgram(int top, int itop);

// Clears both memories and all registers.
void ResetVectorUnit();

} // namespace Ps2Host

#endif
