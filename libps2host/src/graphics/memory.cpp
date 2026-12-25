#include "graphics/memory.h"

#include <cstring>

namespace Ps2Host {

alignas(16) std::uint8_t videoMemory[kMemorySize];

namespace {

// Memory is made of pages of 32 blocks, a block of 4 columns, and a column of 16 words.
constexpr std::uint32_t kColumnSize = 64;

// The place of each block in a page.
constexpr std::uint8_t kBlocks32[4][8] = {{0, 1, 4, 5, 16, 17, 20, 21},
                                          {2, 3, 6, 7, 18, 19, 22, 23},
                                          {8, 9, 12, 13, 24, 25, 28, 29},
                                          {10, 11, 14, 15, 26, 27, 30, 31}};
constexpr std::uint8_t kBlocks4[8][4] = {{0, 2, 8, 10},    {1, 3, 9, 11},    {4, 6, 12, 14},   {5, 7, 13, 15},
                                         {16, 18, 24, 26}, {17, 19, 25, 27}, {20, 22, 28, 30}, {21, 23, 29, 31}};

// The place of each pixel in the first half of a column's rows, in pixels.
constexpr std::uint8_t kPixels32[2][8] = {{0, 1, 4, 5, 8, 9, 12, 13}, {2, 3, 6, 7, 10, 11, 14, 15}};
constexpr std::uint8_t kPixels8[2][16] = {{0, 4, 16, 20, 32, 36, 48, 52, 2, 6, 18, 22, 34, 38, 50, 54},
                                          {8, 12, 24, 28, 40, 44, 56, 60, 10, 14, 26, 30, 42, 46, 58, 62}};
constexpr std::uint8_t kPixels4[2][8] = {{0, 8, 32, 40, 64, 72, 96, 104}, {16, 24, 48, 56, 80, 88, 112, 120}};

// The place of each pixel in a column with 16 bits a pixel, in pixels.
constexpr std::uint8_t kPixels16[2][16] = {{0, 2, 8, 10, 16, 18, 24, 26, 1, 3, 9, 11, 17, 19, 25, 27},
                                           {4, 6, 12, 14, 20, 22, 28, 30, 5, 7, 13, 15, 21, 23, 29, 31}};

// The byte that each pixel of a page starts at. Pictures and depth buffers are used for every pixel that's drawn, so
// theirs are worked out ahead. A depth buffer has its blocks in another order, so that it doesn't use the same ones as
// a picture at a time.
constexpr std::uint32_t kDepthBlocks = 24;

constexpr Page32 MakePage32(std::uint32_t otherBlocks) {
    Page32 page = {};
    for (int y = 0; y < 32; y++) {
        for (int x = 0; x < 64; x++) {
            const std::uint32_t block = kBlocks32[y / 8][x / 8] ^ otherBlocks;
            const std::uint32_t column = static_cast<std::uint32_t>(y % 8 / 2);
            page.bytes[y][x] =
                static_cast<std::uint16_t>(block * kBlockSize + column * kColumnSize + kPixels32[y & 1][x % 8] * 4u);
        }
    }
    return page;
}

// The blocks of a 16-bit format are 16 by 8 pixels. There are two orders, and the other one is kBlocks4.
constexpr std::uint8_t kBlocks16S[8][4] = {{0, 2, 16, 18}, {1, 3, 17, 19}, {8, 10, 24, 26},  {9, 11, 25, 27},
                                           {4, 6, 20, 22}, {5, 7, 21, 23}, {12, 14, 28, 30}, {13, 15, 29, 31}};

constexpr Page16 MakePage16(const std::uint8_t (&blocks)[8][4], std::uint32_t otherBlocks) {
    Page16 page = {};
    for (int y = 0; y < 64; y++) {
        for (int x = 0; x < 64; x++) {
            const std::uint32_t block = blocks[y / 8][x / 16] ^ otherBlocks;
            const std::uint32_t column = static_cast<std::uint32_t>(y % 8 / 2);
            page.bytes[y][x] =
                static_cast<std::uint16_t>(block * kBlockSize + column * kColumnSize + kPixels16[y & 1][x % 16] * 2u);
        }
    }
    return page;
}

} // namespace

constinit const Page32 kColourPage = MakePage32(0);
constinit const Page32 kDepthPage = MakePage32(kDepthBlocks);
constinit const Page16 kColourPage16 = MakePage16(kBlocks4, 0);
constinit const Page16 kColourPage16S = MakePage16(kBlocks16S, 0);
constinit const Page16 kDepthPage16 = MakePage16(kBlocks4, kDepthBlocks);
constinit const Page16 kDepthPage16S = MakePage16(kBlocks16S, kDepthBlocks);

namespace {

// Rows 2 and 3 of a column are like rows 0 and 1, one byte or half a byte further and with halves of 8 words swapped.
// The columns take turns at which rows are swapped.
bool IsSwapped(int y) {
    return ((y >> 1 ^ y >> 2) & 1) != 0;
}

struct Place {
    std::uint32_t byte;
    int shift; // of half a byte
};

Place Find(const Buffer& buffer, int x, int y) {
    if (buffer.format == kIndexed8) {
        const int page = y / 64 * (buffer.width / 2) + x / 128;
        const std::uint32_t column = static_cast<std::uint32_t>(y % 16 / 4) * kColumnSize;
        const int from = IsSwapped(y) ? (x % 16) ^ 4 : x % 16;
        const std::uint32_t pixel = kPixels8[y & 1][from] + (y >> 1 & 1);
        return {BlockAt(buffer, page, kBlocks32[y % 64 / 16][x % 128 / 16]) + column + pixel, 0};
    }
    const int page = y / 128 * (buffer.width / 2) + x / 128;
    const std::uint32_t column = static_cast<std::uint32_t>(y % 16 / 4) * kColumnSize;
    const int within = x % 32;
    const int from = IsSwapped(y) ? (within % 8) ^ 4 : within % 8;
    const std::uint32_t pixel = kPixels4[y & 1][from] + static_cast<std::uint32_t>(within / 8 * 2) + (y >> 1 & 1);
    return {BlockAt(buffer, page, kBlocks4[y % 128 / 16][x % 128 / 32]) + column + pixel / 2,
            static_cast<int>(pixel % 2 * 4)};
}

} // namespace

std::uint32_t ReadSmall(Buffer buffer, int x, int y) {
    const Place place = Find(buffer, x, y);
    const int value = videoMemory[place.byte] >> place.shift;
    return static_cast<std::uint32_t>(buffer.format == kIndexed4 ? value & 0xF : value);
}

void WriteSmall(Buffer buffer, int x, int y, std::uint32_t value) {
    const Place place = Find(buffer, x, y);
    if (buffer.format == kIndexed4) {
        const int kept = videoMemory[place.byte] & ~(0xF << place.shift);
        value = static_cast<std::uint32_t>(kept | static_cast<int>(value & 0xF) << place.shift);
    }
    videoMemory[place.byte] = static_cast<std::uint8_t>(value);
}

void ClearVideoMemory() {
    std::memset(videoMemory, 0, sizeof(videoMemory));
}

} // namespace Ps2Host
