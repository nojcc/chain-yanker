#pragma once

#include <string>
#include <vector>

#include "copy/file.h"

// The game's executable, an ELF file for a 32-bit little-endian MIPS processor. Its program headers say which part of
// the file goes to which address in the PS2's memory.
namespace Files {

struct Program {
    struct Segment {
        uint32_t address;
        uint32_t offset;
        uint32_t size;
    };
    std::vector<unsigned char> data;
    std::vector<Segment> segments;

    // Returns the bytes that the file puts at an address, or null if one segment doesn't have them all.
    const unsigned char* Find(uint32_t address, uint32_t size) const;
};

// Returns false, after setting error, if it isn't such a file or it's incomplete.
bool ReadProgram(const File& file, Program* program, std::string* error);

} // namespace Files
