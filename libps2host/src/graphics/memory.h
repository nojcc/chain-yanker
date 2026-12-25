// The graphics chip's 4 MB of video memory. Pixels aren't in rows there. Each format has its own order, so an image
// copied in as one format can be read as another, as many programs do.
#ifndef PS2HOST_GRAPHICS_MEMORY_H
#define PS2HOST_GRAPHICS_MEMORY_H

#include <cstdint>
#include <cstring>

// For what is done for every pixel. The compiler can only leave out the parts that a shape doesn't use, and choose once
// for the whole shape, if there are no calls in between.
#ifdef _MSC_VER
#define PIXEL_CODE __forceinline
#else
#define PIXEL_CODE __attribute__((always_inline)) inline
#endif

namespace Ps2Host {

enum PixelFormat {
    kColour32 = 0x00,
    kColour24 = 0x01, // laid out like 32 bits, without the opacity
    kColour16 = 0x02,
    kColour16S = 0x0A,
    kIndexed8 = 0x13,
    kIndexed4 = 0x14,
    kIndexed8H = 0x1B,  // in the highest bits of 32-bit pixels: 24 to 31,
    kIndexed4HL = 0x24, // 24 to 27,
    kIndexed4HH = 0x2C, // and 28 to 31
    kDepth32 = 0x30,
    kDepth24 = 0x31,
    kDepth16 = 0x32,
    kDepth16S = 0x3A,
};

// How many bits a pixel has, or 0 if there is no such format.
PIXEL_CODE constexpr int PixelBits(int format) {
    switch (format) {
    case kColour32:
    case kDepth32:
        return 32;
    case kColour24:
    case kDepth24:
        return 24;
    case kColour16:
    case kColour16S:
    case kDepth16:
    case kDepth16S:
        return 16;
    case kIndexed8:
    case kIndexed8H:
        return 8;
    case kIndexed4:
    case kIndexed4HL:
    case kIndexed4HH:
        return 4;
    default:
        return 0;
    }
}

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
extern const Page16 kColourPage16, kColourPage16S, kDepthPage16, kDepthPage16S;

PIXEL_CODE std::uint32_t BlockAt(const Buffer& buffer, int page, int block) {
    return (static_cast<std::uint32_t>(buffer.address + page * 32 + block) * kBlockSize) % kMemorySize;
}

// The byte that a pixel starts at. The formats with 4 or 8 bits, except those in 32-bit pixels, have an order of their
// own. The coordinates are never less than 0.
PIXEL_CODE std::uint32_t PlaceOf(const Buffer& buffer, int x, int y) {
    const unsigned int column = static_cast<unsigned int>(x), row = static_cast<unsigned int>(y);
    const int page = static_cast<int>(row / (PixelBits(buffer.format) == 16 ? 64 : 32)) * buffer.width +
                     static_cast<int>(column / 64);
    std::uint32_t within = 0;
    switch (buffer.format) {
    case kColour16:
        within = kColourPage16.bytes[row % 64][column % 64];
        break;
    case kColour16S:
        within = kColourPage16S.bytes[row % 64][column % 64];
        break;
    case kDepth16:
        within = kDepthPage16.bytes[row % 64][column % 64];
        break;
    case kDepth16S:
        within = kDepthPage16S.bytes[row % 64][column % 64];
        break;
    case kDepth32:
    case kDepth24:
        within = kDepthPage.bytes[row % 32][column % 64];
        break;
    default:
        within = kColourPage.bytes[row % 32][column % 64];
        break;
    }
    return (BlockAt(buffer, page, 0) + within) % kMemorySize;
}

// The formats with 4 or 8 bits in an order of their own.
PIXEL_CODE constexpr bool IsSmall(int format) {
    return format == kIndexed8 || format == kIndexed4;
}
// These get a copy of the buffer: with a reference, the compiler would have to read the buffer again after every call.
std::uint32_t ReadSmall(Buffer buffer, int x, int y);
void WriteSmall(Buffer buffer, int x, int y, std::uint32_t value);

// Where the bits of a pixel start in a 32-bit one, and which there are.
PIXEL_CODE constexpr int FirstBitOf(int format) {
    return format == kIndexed8H || format == kIndexed4HL ? 24 : format == kIndexed4HH ? 28 : 0;
}
PIXEL_CODE constexpr std::uint32_t MaskOf(int format) {
    return 0xFFFFFFFF >> (32 - PixelBits(format));
}

// A pixel's bits as they are.
PIXEL_CODE std::uint32_t ReadPixel(const Buffer& buffer, int x, int y) {
    if (IsSmall(buffer.format)) {
        return ReadSmall(buffer, x, y);
    }
    const std::uint8_t* from = &videoMemory[PlaceOf(buffer, x, y)];
    if (PixelBits(buffer.format) == 16) {
        std::uint16_t value;
        std::memcpy(&value, from, sizeof(value));
        return value;
    }
    std::uint32_t word;
    std::memcpy(&word, from, sizeof(word));
    return word >> FirstBitOf(buffer.format) & MaskOf(buffer.format);
}

PIXEL_CODE void WritePixel(const Buffer& buffer, int x, int y, std::uint32_t value) {
    if (IsSmall(buffer.format)) {
        WriteSmall(buffer, x, y, value);
        return;
    }
    std::uint8_t* to = &videoMemory[PlaceOf(buffer, x, y)];
    if (PixelBits(buffer.format) == 16) {
        const std::uint16_t half = static_cast<std::uint16_t>(value);
        std::memcpy(to, &half, sizeof(half));
        return;
    }
    if (PixelBits(buffer.format) != 32) {
        const std::uint32_t mask = MaskOf(buffer.format) << FirstBitOf(buffer.format);
        std::uint32_t before;
        std::memcpy(&before, to, sizeof(before));
        value = (before & ~mask) | (value << FirstBitOf(buffer.format) & mask);
    }
    std::memcpy(to, &value, sizeof(value));
}

// 16 bits have 5 for each of red, green and blue, which are the highest of 8, and one for the opacity.
PIXEL_CODE constexpr std::uint32_t Widen(std::uint32_t value) {
    return (value & 0x1F) << 3 | (value & 0x3E0) << 6 | (value & 0x7C00) << 9;
}

// What a pixel of a picture is as a 32-bit colour, and the other way round. The opacity is 0x80 in a format without
// one, or if its one bit is set.
PIXEL_CODE std::uint32_t ReadColour(const Buffer& buffer, int x, int y) {
    const std::uint32_t value = ReadPixel(buffer, x, y);
    switch (PixelBits(buffer.format)) {
    case 16:
        return Widen(value) | (value & 0x8000) << 16;
    case 24:
        return value | 0x80000000;
    default:
        return value;
    }
}

PIXEL_CODE void WriteColour(const Buffer& buffer, int x, int y, std::uint32_t colour) {
    if (PixelBits(buffer.format) == 16) {
        colour = (colour >> 3 & 0x1F) | (colour >> 6 & 0x3E0) | (colour >> 9 & 0x7C00) | (colour >> 16 & 0x8000);
    }
    WritePixel(buffer, x, y, colour);
}

// A part of a buffer, in its pixels. The right and the bottom are the first ones outside.
struct Area {
    int left, top, right, bottom;
};

constexpr int kPages = 512;
constexpr int kBlocksInPage = 32;

// How many pixels a page has.
struct PageSize {
    int width, height;
};
constexpr PageSize SizeOfPage(int format) {
    return format == kIndexed4       ? PageSize{128, 128}
           : format == kIndexed8     ? PageSize{128, 64}
           : PixelBits(format) == 16 ? PageSize{64, 64}
                                     : PageSize{64, 32};
}

// Calls a function for each page that a part of a buffer is in, with its number and where its top left pixel is in the
// buffer.
template <typename Function> void ForEachPage(const Buffer& buffer, const Area& area, const Function& function) {
    if (area.left >= area.right || area.top >= area.bottom) {
        return;
    }
    const PageSize size = SizeOfPage(buffer.format);
    const int perRow = buffer.width * 64 / size.width;
    for (int row = area.top / size.height; row <= (area.bottom - 1) / size.height; row++) {
        for (int column = area.left / size.width; column <= (area.right - 1) / size.width; column++) {
            const int number = buffer.address / kBlocksInPage + row * perRow + column;
            function(number % kPages, column * size.width, row * size.height);
            if (buffer.address % kBlocksInPage != 0) {
                function((number + 1) % kPages, column * size.width, row * size.height);
            }
        }
    }
}

void ClearVideoMemory();

} // namespace Ps2Host

#endif
