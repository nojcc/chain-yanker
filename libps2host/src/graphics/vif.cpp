#include "graphics/vif.h"

#include <algorithm>
#include <cstdint>
#include <cstring>

#include "graphics/chip.h"
#include "graphics/vector_unit.h"

namespace Ps2Host {
namespace {

enum Command {
    kNothing = 0x00,
    kSetCycle = 0x01,
    kSetOffset = 0x02,
    kSetBase = 0x03,
    kSetItop = 0x04,
    kSetMode = 0x05,
    kMaskPath3 = 0x06,
    kSetMark = 0x07,
    kFlushEnd = 0x10,
    kFlush = 0x11,
    kFlushAll = 0x13,
    kStart = 0x14,
    kStartAfterPackets = 0x15,
    kContinue = 0x17,
    kSetMask = 0x20,
    kSetRow = 0x30,
    kSetColumn = 0x31,
    kLoadProgram = 0x4A,
    kDirect = 0x50,
    kDirectAfterImages = 0x51,
    kUnpack = 0x60, // and all after it
};

// What codes change for the ones after them.
struct {
    int read = 1, written = 1; // in each cycle of vectors
    int mode = 0;
    std::uint32_t mask = 0;
    std::uint32_t row[4] = {}, column[4] = {};
    // Data can go to two places in turn, so that a program works on one while the other fills.
    int base = 0, offset = 0, top = 0;
    bool isSecond = false;
    int itop = 0;
} settings;

// The code that waits for data, and what has come of it.
struct {
    std::uint32_t code;
    int left; // words
    std::uint32_t words[1024];
    int count;
} waiting;

int CommandIn(std::uint32_t code) {
    return static_cast<int>(code >> 24 & 0x7F);
}

int ValueIn(std::uint32_t code) {
    return static_cast<int>(code & 0xFFFF);
}

int CountIn(std::uint32_t code) {
    const int count = static_cast<int>(code >> 16 & 0xFF);
    return count != 0 ? count : 256;
}

// The formats of packed vectors: 1 to 4 numbers of 32, 16 or 8 bits, or a colour with 5 bits for each number and 1 for
// the last.
int NumbersIn(std::uint32_t code) {
    return static_cast<int>(code >> 26 & 3) + 1;
}

int BitsIn(std::uint32_t code) {
    return 32 >> (code >> 24 & 3);
}

bool IsShortColour(std::uint32_t code) {
    return (code >> 24 & 0xF) == 0xF;
}

int BitsForVector(std::uint32_t code) {
    return IsShortColour(code) ? 16 : NumbersIn(code) * BitsIn(code);
}

// The words of data that follow a code.
int WordsAfter(std::uint32_t code) {
    const int command = CommandIn(code);
    if (command >= kUnpack) {
        // The count is of the vectors written, and some of those may not come from the data.
        const int count = CountIn(code), written = settings.written;
        const int vectors = written <= settings.read
                                ? count
                                : count / written * settings.read + std::min(count % written, settings.read);
        return (vectors * BitsForVector(code) + 31) / 32;
    }
    switch (command) {
    case kSetMask:
        return 1;
    case kSetRow:
    case kSetColumn:
        return 4;
    case kLoadProgram:
        return CountIn(code) * 2;
    case kDirect:
    case kDirectAfterImages:
        return (ValueIn(code) != 0 ? ValueIn(code) : 0x10000) * 4;
    default:
        return 0;
    }
}

std::uint32_t NumberAt(const unsigned char* data, int index, int bits, bool isSigned) {
    std::uint32_t number = 0;
    std::memcpy(&number, data + index * (bits / 8), static_cast<std::size_t>(bits / 8));
    if (isSigned && bits < 32 && (number >> (bits - 1)) != 0) {
        number |= ~0u << bits;
    }
    return number;
}

// The vector at this place in the data. The console leaves the fields that a format doesn't have undefined. They're 0
// here.
Vector VectorAt(const unsigned char* data, int index, std::uint32_t code) {
    if (IsShortColour(code)) {
        const std::uint32_t colour = NumberAt(data, index, 16, false);
        return {{(colour & 31) << 3, (colour >> 5 & 31) << 3, (colour >> 10 & 31) << 3, (colour >> 15) << 7}};
    }
    const int numbers = NumbersIn(code), bits = BitsIn(code);
    const bool isSigned = (code >> 14 & 1) == 0;
    Vector vector = {};
    for (int i = 0; i < 4; i++) {
        if (numbers == 1) {
            vector.field[i] = NumberAt(data, index, bits, isSigned);
        } else if (i < numbers) {
            vector.field[i] = NumberAt(data, index * numbers + i, bits, isSigned);
        }
    }
    return vector;
}

// Writes a vector the way that the mask and the mode say, by its place in a cycle.
void WriteVector(Vector& target, const Vector& source, int place, bool hasData, std::uint32_t code) {
    const bool isMasked = (code >> 28 & 1) != 0;
    const int line = std::min(place, 3);
    for (int i = 0; i < 4; i++) {
        switch (isMasked ? settings.mask >> (line * 8 + i * 2) & 3 : hasData ? 0 : 1) {
        case 0: {
            std::uint32_t value = hasData ? source.field[i] : settings.row[i];
            if (hasData && !IsShortColour(code)) {
                // Added to the row, which can keep the sum for the next vector, or the vector itself.
                value += settings.mode == 1 || settings.mode == 2 ? settings.row[i] : 0;
                settings.row[i] = settings.mode >= 2 ? value : settings.row[i];
            }
            target.field[i] = value;
            break;
        }
        case 1:
            target.field[i] = settings.row[i];
            break;
        case 2:
            target.field[i] = settings.column[line];
            break;
        default: // stays as it is
            break;
        }
    }
}

void Unpack(std::uint32_t code, const unsigned char* data) {
    const int count = CountIn(code), written = settings.written, read = settings.read;
    const int first = (ValueIn(code) & 0x3FF) + ((code >> 15 & 1) != 0 ? settings.top : 0);
    int next = 0;
    for (int i = 0; i < count; i++) {
        // A cycle either leaves out the vectors after the ones that it writes, or fills up after the ones that it
        // reads.
        const int place = i % written;
        const int address = first + (written <= read ? i / written * read + place : i);
        const bool hasData = written <= read || place < read;
        WriteVector(vectorMemory[address % kVectorMemorySize], hasData ? VectorAt(data, next, code) : Vector{}, place,
                    hasData, code);
        next += hasData ? 1 : 0;
    }
}

const char* StartProgram(std::uint32_t code) {
    const int top = settings.top, itop = settings.itop;
    settings.isSecond = !settings.isSecond;
    settings.top = (settings.base + (settings.isSecond ? settings.offset : 0)) % kVectorMemorySize;
    const bool isDone =
        CommandIn(code) == kContinue ? ContinueProgram(top, itop) : RunProgram(ValueIn(code), top, itop);
    return isDone ? nullptr : "runs a program that doesn't end";
}

// Runs a code once all of its data is there.
const char* RunCode(std::uint32_t code, const unsigned char* data) {
    const int command = CommandIn(code), value = ValueIn(code);
    if (command >= kUnpack) {
        Unpack(code, data);
        return nullptr;
    }
    switch (command) {
    case kSetCycle:
        // Writing 0 vectors in a cycle has no meaning. This makes it one, so that everything is written.
        settings.read = value & 0xFF;
        settings.written = std::max(value >> 8, 1);
        break;
    case kSetOffset:
        settings.offset = value & 0x3FF;
        settings.isSecond = false;
        settings.top = settings.base;
        break;
    case kSetBase:
        settings.base = value & 0x3FF;
        break;
    case kSetItop:
        settings.itop = value & 0x3FF;
        break;
    case kSetMode:
        settings.mode = value & 3;
        break;
    case kSetMask:
        std::memcpy(&settings.mask, data, sizeof(settings.mask));
        break;
    case kSetRow:
        std::memcpy(settings.row, data, sizeof(settings.row));
        break;
    case kSetColumn:
        std::memcpy(settings.column, data, sizeof(settings.column));
        break;
    case kLoadProgram:
        WriteProgram(value % kProgramMemorySize, data, CountIn(code));
        break;
    case kStart:
    case kStartAfterPackets:
    case kContinue:
        return StartProgram(code);
    case kNothing:
    case kMaskPath3:
    case kSetMark:
    case kFlushEnd: // waiting for something that has already finished
    case kFlush:
    case kFlushAll:
        break;
    default:
        return "has an unknown code";
    }
    return nullptr;
}

} // namespace

const char* TakeWords(const unsigned char* data, int count) {
    while (count > 0) {
        if (waiting.left == 0) {
            std::memcpy(&waiting.code, data, sizeof(waiting.code));
            data += 4;
            count--;
            waiting.count = 0;
            waiting.left = WordsAfter(waiting.code);
            if (waiting.left == 0) {
                if (const char* error = RunCode(waiting.code, nullptr)) {
                    return error;
                }
            }
            continue;
        }
        const int command = CommandIn(waiting.code);
        const bool isDirect = command == kDirect || command == kDirectAfterImages;
        if (waiting.count == 0 && !isDirect && waiting.left <= count) {
            // All of it is here, so it doesn't have to be collected.
            const int size = waiting.left;
            waiting.left = 0;
            if (const char* error = RunCode(waiting.code, data)) {
                return error;
            }
            data += size * 4;
            count -= size;
            continue;
        }
        std::memcpy(&waiting.words[waiting.count++], data, 4);
        data += 4;
        count--;
        waiting.left--;
        if (isDirect) {
            if (waiting.count == 4) {
                waiting.count = 0;
                std::uint64_t packet[2];
                std::memcpy(packet, waiting.words, sizeof(packet));
                WriteDirectPacket(packet);
            }
        } else if (waiting.left == 0) {
            if (const char* error = RunCode(waiting.code, reinterpret_cast<const unsigned char*>(waiting.words))) {
                return error;
            }
        }
    }
    return nullptr;
}

void DropCode() {
    waiting.left = 0;
    waiting.count = 0;
}

void ResetVif() {
    DropCode();
    settings = {};
}

} // namespace Ps2Host
