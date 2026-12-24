#include "graphics/memory.h"

#include <cstring>

namespace Ps2Host {
namespace {

// Memory is made of pages of 32 blocks, a block of 4 columns, and a column of 16 words.
constexpr std::uint32_t kMemorySize = 4 * 1024 * 1024;
constexpr std::uint32_t kBlockSize = 256;
constexpr std::uint32_t kColumnSize = 64;

alignas(16) std::uint8_t memory[kMemorySize];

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

// Rows 2 and 3 of a column are like rows 0 and 1, one byte or half a byte further and with halves of 8 words swapped.
// The columns take turns at which rows are swapped.
bool IsSwapped(int y) {
    return ((y >> 1 ^ y >> 2) & 1) != 0;
}

struct Place {
    std::uint32_t byte;
    int shift; // of half a byte
};

std::uint32_t BlockAt(const Buffer& buffer, int page, int block) {
    return (static_cast<std::uint32_t>(buffer.address + page * 32 + block) * kBlockSize) % kMemorySize;
}

Place Find(const Buffer& buffer, int x, int y) {
    if (buffer.format == kIndexed8) {
        const int page = y / 64 * (buffer.width / 2) + x / 128;
        const std::uint32_t column = static_cast<std::uint32_t>(y % 16 / 4) * kColumnSize;
        const int from = IsSwapped(y) ? (x % 16) ^ 4 : x % 16;
        const std::uint32_t pixel = kPixels8[y & 1][from] + (y >> 1 & 1);
        return {BlockAt(buffer, page, kBlocks32[y % 64 / 16][x % 128 / 16]) + column + pixel, 0};
    }
    if (buffer.format == kIndexed4) {
        const int page = y / 128 * (buffer.width / 2) + x / 128;
        const std::uint32_t column = static_cast<std::uint32_t>(y % 16 / 4) * kColumnSize;
        const int within = x % 32;
        const int from = IsSwapped(y) ? (within % 8) ^ 4 : within % 8;
        const std::uint32_t pixel = kPixels4[y & 1][from] + static_cast<std::uint32_t>(within / 8 * 2) + (y >> 1 & 1);
        return {BlockAt(buffer, page, kBlocks4[y % 128 / 16][x % 128 / 32]) + column + pixel / 2,
                static_cast<int>(pixel % 2 * 4)};
    }
    const int page = y / 32 * buffer.width + x / 64;
    // A depth buffer has its blocks in another order, so that it doesn't use the same ones as a picture at a time.
    const int block = kBlocks32[y % 32 / 8][x % 64 / 8] ^ (buffer.format == kDepth32 ? 24 : 0);
    const std::uint32_t column = static_cast<std::uint32_t>(y % 8 / 2) * kColumnSize;
    return {BlockAt(buffer, page, block) + column + kPixels32[y & 1][x % 8] * 4u, 0};
}

} // namespace

bool IsSupported(int format) {
    return format == kColour32 || format == kIndexed8 || format == kIndexed4 || format == kDepth32;
}

std::uint32_t ReadPixel(const Buffer& buffer, int x, int y) {
    const Place place = Find(buffer, x, y);
    if (buffer.format == kIndexed8) {
        return memory[place.byte];
    }
    if (buffer.format == kIndexed4) {
        return memory[place.byte] >> place.shift & 0xF;
    }
    std::uint32_t value;
    std::memcpy(&value, &memory[place.byte], sizeof(value));
    return value;
}

void WritePixel(const Buffer& buffer, int x, int y, std::uint32_t value) {
    const Place place = Find(buffer, x, y);
    if (buffer.format == kIndexed8) {
        memory[place.byte] = static_cast<std::uint8_t>(value);
    } else if (buffer.format == kIndexed4) {
        const int kept = memory[place.byte] & ~(0xF << place.shift);
        memory[place.byte] = static_cast<std::uint8_t>(kept | static_cast<int>(value & 0xF) << place.shift);
    } else {
        std::memcpy(&memory[place.byte], &value, sizeof(value));
    }
}

void ClearVideoMemory() {
    std::memset(memory, 0, sizeof(memory));
}

} // namespace Ps2Host
