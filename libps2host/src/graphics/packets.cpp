// The way to the graphics chip: the DMA controller follows a chain of packets, VIF1 reads their codes, and the GIF
// turns what they send into writes to the chip's registers.
#include <cstdint>
#include <cstring>

#include <SDL3/SDL.h>

#include "graphics/chip.h"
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

// The GIF. A packet can come in parts, so it goes on where the last part ended.
struct {
    std::uint64_t tag, names;
    int loops; // left to do
    int next;  // the next of the registers it names
} gif;

int RegisterCount() {
    const int count = static_cast<int>(gif.tag >> 60);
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

int NextName() {
    const int name = static_cast<int>(gif.names >> (gif.next * 4) & 0xF);
    if (++gif.next == RegisterCount()) {
        gif.next = 0;
        gif.loops--;
    }
    return name;
}

// VIF1. A code and its data can also come in parts.
struct {
    int left; // words of data for the last code
    std::uint32_t words[4];
    int count;
    bool isBroken;
} vif;

void TakeCode(std::uint32_t code) {
    const int command = static_cast<int>(code >> 24 & 0x7F);
    const std::uint32_t immediate = code & 0xFFFF;
    switch (command) {
    case 0x50: // DIRECT and DIRECTHL: a packet for the chip
    case 0x51:
        vif.left = static_cast<int>(immediate != 0 ? immediate : 0x10000) * 4;
        break;
    case 0x00: // nothing, or about how data is unpacked, or waiting for something that has already finished
    case 0x01:
    case 0x02:
    case 0x03:
    case 0x04:
    case 0x05:
    case 0x06:
    case 0x07:
    case 0x10:
    case 0x11:
    case 0x13:
        break;
    default:
        // Without the second vector unit, what follows has no meaning.
        LogUnsupported("the second vector unit");
        vif.isBroken = true;
        break;
    }
}

void TakeWords(const unsigned char* data, int count) {
    for (int i = 0; i < count && !vif.isBroken; i++) {
        std::uint32_t word;
        std::memcpy(&word, data + i * 4, sizeof(word));
        if (vif.left == 0) {
            TakeCode(word);
            continue;
        }
        vif.left--;
        vif.words[vif.count++] = word;
        if (vif.count == 4) {
            vif.count = 0;
            const std::uint64_t packet[2] = {vif.words[0] | static_cast<std::uint64_t>(vif.words[1]) << 32,
                                             vif.words[2] | static_cast<std::uint64_t>(vif.words[3]) << 32};
            WritePacket(packet);
        }
    }
}

bool LogBroken(const char* why, std::uint32_t address) {
    SDL_LogError(SDL_LOG_CATEGORY_VIDEO, "Graphics: a chain of packets %s at 0x%08X", why, address);
    ResetPackets();
    return false;
}

} // namespace

void ResetPackets() {
    gif = {};
    vif = {};
}

void WritePacket(const std::uint64_t (&data)[2]) {
    if (gif.loops == 0) {
        gif.tag = data[0];
        gif.names = data[1];
        gif.loops = static_cast<int>(data[0] & 0x7FFF);
        gif.next = 0;
        const int form = static_cast<int>(data[0] >> 58 & 3);
        if (form == 0 && gif.loops != 0 && (data[0] >> 46 & 1) != 0) {
            WriteRegister(kPrim, data[0] >> 47 & 0x7FF);
        }
        return;
    }
    switch (gif.tag >> 58 & 3) {
    case 0:
        WritePacked(NextName(), data);
        break;
    case 1:
        // Two registers of 64 bits. An odd number of them leaves the last half unused.
        for (int i = 0; i < 2 && gif.loops != 0; i++) {
            const int name = NextName();
            if (name < 0xE) {
                WriteRegister(name, data[i]);
            }
        }
        break;
    default:
        WriteImage(data[0]);
        WriteImage(data[1]);
        gif.loops--;
        break;
    }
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
        WritePacket(data);
    }
}

bool SendChain(Channel channel, unsigned int address) {
    // More packets than fit in the console's memory means that the chain is a loop.
    constexpr int kMaxTags = 32 * 1024 * 1024 / 16;
    std::uint32_t returns[2];
    int depth = 0;
    vif = {};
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
            TakeWords(tag + 8, 2);
            TakeWords(from, static_cast<int>(size / 4));
        }
        if (vif.isBroken) {
            ResetPackets();
            return false;
        }
        if (isLast) {
            return true;
        }
        address = next;
    }
    return LogBroken("doesn't end", address);
}

} // namespace Ps2Host
