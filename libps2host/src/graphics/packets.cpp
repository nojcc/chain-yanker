// The way to the graphics chip: the DMA controller follows a chain of packets, and the GIF turns what they send into
// writes to the chip's registers.
#include <cstdint>
#include <cstring>

#include <SDL3/SDL.h>

#include "graphics/chip.h"
#include "graphics/vector_unit.h"
#include "graphics/vif.h"
#include "ps2host/graphics.h"

namespace Ps2Host {
namespace {

constexpr std::uint32_t kAddressMask = 0x0FFFFFFF;
constexpr std::uint32_t kFirstAddress = 0x01000000;
constexpr int kMaxRanges = 32;

struct Range {
    unsigned char* start;
    std::size_t size;
    std::uint32_t address;
};
Range ranges[kMaxRanges];
int rangeCount;
std::uint32_t nextAddress = kFirstAddress;

// Memory at an address, or null if not all of it is in one range.
const unsigned char* Find(std::uint32_t address, std::size_t size) {
    address &= kAddressMask;
    for (int i = 0; i < rangeCount; i++) {
        const Range& range = ranges[i];
        if (address >= range.address && address - range.address <= range.size &&
            size <= range.size - (address - range.address)) {
            return range.start + (address - range.address);
        }
    }
    return nullptr;
}

// The GIF. A packet can come in parts, so it goes on where the last part ended. Each of the three ways to the GIF has
// its own packet.
struct Packet {
    std::uint64_t tag, names;
    int loops; // left to do
    int next;  // the next of the registers it names
};
Packet fromProgram, fromVif, fromMemory;

int RegisterCount(const Packet& packet) {
    const int count = static_cast<int>(packet.tag >> 60);
    return count != 0 ? count : 16;
}

// Turns the packed form of a register, in 128 bits, into what the register holds.
void WritePacked(int name, const std::uint64_t (&data)[2]) {
    static std::uint64_t q; // from the last texture position
    const std::uint64_t low = data[0], high = data[1];
    switch (name) {
    case kRgbaq:
        WriteRegister(kRgbaq, (low & 0xFF) | (low >> 32 & 0xFF) << 8 | (high & 0xFF) << 16 | (high >> 32 & 0xFF) << 24 |
                                  q << 32);
        break;
    case kSt:
        q = high & 0xFFFFFFFF;
        WriteRegister(kSt, low);
        break;
    case kUv:
        WriteRegister(kUv, (low & 0x3FFF) | (low >> 32 & 0x3FFF) << 16);
        break;
    case kFog:
        WriteRegister(kFog, (high >> 36 & 0xFF) << 56);
        break;
    case kXyzf2:
    case kXyz2: {
        const bool isLast = (high >> 47 & 1) == 0;
        const std::uint64_t position = (low & 0xFFFF) | (low >> 32 & 0xFFFF) << 16;
        if (name == kXyz2) {
            WriteRegister(isLast ? kXyz2 : kXyz3, position | (high & 0xFFFFFFFF) << 32);
        } else {
            WriteRegister(isLast ? kXyzf2 : kXyzf3,
                          position | (high >> 4 & 0xFFFFFF) << 32 | (high >> 36 & 0xFF) << 56);
        }
        break;
    }
    case 0xE: // any register, by its number
        WriteRegister(static_cast<int>(high & 0xFF), low);
        break;
    case 0xF:
        break;
    default:
        WriteRegister(name, low);
        break;
    }
}

int NextName(Packet& packet) {
    const int name = static_cast<int>(packet.names >> (packet.next * 4) & 0xF);
    if (++packet.next == RegisterCount(packet)) {
        packet.next = 0;
        packet.loops--;
    }
    return name;
}

// Takes the next 16 bytes of a packet.
void WritePacket(Packet& packet, const std::uint64_t (&data)[2]) {
    if (packet.loops == 0) {
        packet.tag = data[0];
        packet.names = data[1];
        packet.loops = static_cast<int>(data[0] & 0x7FFF);
        packet.next = 0;
        const int form = static_cast<int>(data[0] >> 58 & 3);
        if (form == 0 && packet.loops != 0 && (data[0] >> 46 & 1) != 0) {
            WriteRegister(kPrim, data[0] >> 47 & 0x7FF);
        }
        return;
    }
    switch (packet.tag >> 58 & 3) {
    case 0:
        WritePacked(NextName(packet), data);
        break;
    case 1:
        // Two registers of 64 bits. An odd number of them leaves the last half unused.
        for (int i = 0; i < 2 && packet.loops != 0; i++) {
            const int name = NextName(packet);
            if (name < 0xE) {
                WriteRegister(name, data[i]);
            }
        }
        break;
    default:
        WriteImage(data[0]);
        WriteImage(data[1]);
        packet.loops--;
        break;
    }
}

bool LogBroken(const char* why, std::uint32_t address) {
    SDL_LogError(SDL_LOG_CATEGORY_VIDEO, "Graphics: a chain of packets %s at 0x%08X", why, address);
    ResetPackets();
    return false;
}

} // namespace

void ResetPackets() {
    fromProgram = fromVif = fromMemory = {};
    DropCode();
}

void WriteDirectPacket(const std::uint64_t (&data)[2]) {
    WritePacket(fromVif, data);
}

void SendVectorPacket(int address) {
    // It ends with the last loop of a tag that says so. One that is longer than the memory has no end.
    for (int i = 0; i < kVectorMemorySize; i++) {
        std::uint64_t data[2];
        std::memcpy(data, &vectorMemory[(address + i) % kVectorMemorySize], sizeof(data));
        WritePacket(fromProgram, data);
        if (fromProgram.loops == 0 && (fromProgram.tag >> 15 & 1) != 0) {
            return;
        }
    }
    LogUnsupported("a packet of the vector unit that doesn't end");
    fromProgram = {};
}

bool AddMemory(void* start, std::size_t size) {
    if (reinterpret_cast<std::uintptr_t>(start) % 16 != 0 || size == 0) {
        return false;
    }
    for (int i = 0; i < rangeCount; i++) {
        if (ranges[i].start == start && ranges[i].size == size) {
            return true;
        }
    }
    if (rangeCount == kMaxRanges || size > kAddressMask - nextAddress) {
        return false;
    }
    ranges[rangeCount++] = {static_cast<unsigned char*>(start), size, nextAddress};
    // The space between keeps an address just past one range out of the next.
    nextAddress += static_cast<std::uint32_t>((size + 15) / 16 * 16 + 16);
    return true;
}

unsigned int GetAddress(const void* pointer) {
    const auto place = reinterpret_cast<std::uintptr_t>(pointer);
    for (int i = 0; i < rangeCount; i++) {
        const auto start = reinterpret_cast<std::uintptr_t>(ranges[i].start);
        if (place >= start && place - start < ranges[i].size) {
            return ranges[i].address + static_cast<std::uint32_t>(place - start);
        }
    }
    return 0;
}

void* GetPointer(unsigned int address) {
    return const_cast<unsigned char*>(Find(address, 1));
}

void SendPacket(const void* packet, int size) {
    const unsigned char* from = static_cast<const unsigned char*>(packet);
    for (int i = 0; i < size; i++) {
        std::uint64_t data[2];
        std::memcpy(data, from + i * 16, sizeof(data));
        WritePacket(fromMemory, data);
    }
}

bool SendChain(Channel channel, unsigned int address) {
    // More packets than fit in the console's memory means that the chain is a loop.
    constexpr int kMaxTags = 32 * 1024 * 1024 / 16;
    std::uint32_t returns[2];
    int depth = 0;
    DropCode();
    for (int i = 0; i < kMaxTags; i++) {
        const unsigned char* tag = Find(address, 16);
        if (!tag || address % 16 != 0) {
            return LogBroken("leaves the console's memory", address);
        }
        std::uint32_t words[2];
        std::memcpy(words, tag, sizeof(words));
        const std::uint32_t size = (words[0] & 0xFFFF) * 16;
        const std::uint32_t after = address + 16;
        const std::uint32_t target = words[1] & ~0xFu;
        std::uint32_t data = after, next = after + size;
        bool isLast = false;
        switch (words[0] >> 28 & 7) {
        case 0: // refe
            data = target;
            isLast = true;
            break;
        case 1: // cnt
            break;
        case 2: // next
            next = target;
            break;
        case 3: // ref and refs
        case 4:
            data = target;
            next = after;
            break;
        case 5: // call
            if (depth == 2) {
                return LogBroken("has too many calls", address);
            }
            returns[depth++] = next;
            next = target;
            break;
        case 6: // ret
            isLast = depth == 0;
            next = isLast ? 0 : returns[--depth];
            break;
        default: // end
            isLast = true;
            break;
        }
        const unsigned char* from = Find(data, size);
        if (size != 0 && !from) {
            return LogBroken("sends data from outside the console's memory", address);
        }
        if (channel == kGif) {
            SendPacket(from, static_cast<int>(size / 16));
        } else {
            const char* error = TakeWords(tag + 8, 2);
            if (!error) {
                error = TakeWords(from, static_cast<int>(size / 4));
            }
            if (error) {
                return LogBroken(error, address);
            }
        }
        if (isLast) {
            return true;
        }
        address = next;
    }
    return LogBroken("doesn't end", address);
}

} // namespace Ps2Host
