// The graphics chip's 4 MB of video memory. Pixels aren't in rows there. Each format has its own order, so an image
// copied in as one format can be read as another, as many programs do.
#ifndef PS2HOST_GRAPHICS_MEMORY_H
#define PS2HOST_GRAPHICS_MEMORY_H

#include <cstdint>
#include <cstring>

namespace Ps2Host {

enum PixelFormat {
    kColour32 = 0x00,
    kIndexed8 = 0x13,
    kIndexed4 = 0x14,
    kDepth32 = 0x30,
    kDepth16S = 0x3A,
};

bool IsSupported(int format);

// A buffer in video memory: its address in units of 64 words and its width in units of 64 pixels.
struct Buffer {
    int address;
    int width;
    int format;
};

// Memory is made of pages of 32 blocks.
constexpr std::uint32_t kMemorySize = 4 * 1024 * 1024;
constexpr std::uint32_t kBlockSize = 256;
extern std::uint8_t videoMemory[kMemorySize];

// The byte that each pixel of a page starts at, by row and column.
struct Page32 {
    std::uint16_t bytes[32][64];
};
struct Page16 {
    std::uint16_t bytes[64][64];
};
extern const Page32 kColourPage, kDepthPage;
extern const Page16 kDepthPage16;

inline std::uint32_t BlockAt(const Buffer& buffer, int page, int block) {
    return (static_cast<std::uint32_t>(buffer.address + page * 32 + block) * kBlockSize) % kMemorySize;
}

// The byte that a pixel starts at, in a format with 16 or 32 bits a pixel. The coordinates are never less than 0.
inline std::uint32_t PlaceOf(const Buffer& buffer, int x, int y) {
    const unsigned int column = static_cast<unsigned int>(x), row = static_cast<unsigned int>(y);
    const bool isShort = buffer.format == kDepth16S;
    const int page = static_cast<int>(row / (isShort ? 64 : 32)) * buffer.width + static_cast<int>(column / 64);
    const std::uint32_t within = isShort                     ? kDepthPage16.bytes[row % 64][column % 64]
                                 : buffer.format == kDepth32 ? kDepthPage.bytes[row % 32][column % 64]
                                                             : kColourPage.bytes[row % 32][column % 64];
    return (BlockAt(buffer, page, 0) + within) % kMemorySize;
}

// The formats with 4 or 8 bits a pixel.
std::uint32_t ReadIndex(const Buffer& buffer, int x, int y);
void WriteIndex(const Buffer& buffer, int x, int y, std::uint32_t value);

inline std::uint32_t ReadPixel(const Buffer& buffer, int x, int y) {
    if (buffer.format == kIndexed8 || buffer.format == kIndexed4) {
        return ReadIndex(buffer, x, y);
    }
    std::uint32_t value = 0;
    if (buffer.format == kDepth16S) {
        std::uint16_t depth;
        std::memcpy(&depth, &videoMemory[PlaceOf(buffer, x, y)], sizeof(depth));
        value = depth;
    } else {
        std::memcpy(&value, &videoMemory[PlaceOf(buffer, x, y)], sizeof(value));
    }
    return value;
}

inline void WritePixel(const Buffer& buffer, int x, int y, std::uint32_t value) {
    if (buffer.format == kIndexed8 || buffer.format == kIndexed4) {
        WriteIndex(buffer, x, y, value);
    } else if (buffer.format == kDepth16S) {
        const std::uint16_t depth = static_cast<std::uint16_t>(value);
        std::memcpy(&videoMemory[PlaceOf(buffer, x, y)], &depth, sizeof(depth));
    } else {
        std::memcpy(&videoMemory[PlaceOf(buffer, x, y)], &value, sizeof(value));
    }
}

void ClearVideoMemory();

} // namespace Ps2Host

#endif
