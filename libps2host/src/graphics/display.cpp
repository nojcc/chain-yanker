// The part of the graphics chip that sends a picture from video memory to the television.
#include <cstdint>
#include <cstring>
#include <vector>

#include "graphics/chip.h"
#include "graphics/memory.h"
#include "ps2host/graphics.h"
#include "ps2host/video.h"

namespace Ps2Host {
namespace {

constexpr int kRegisters = 0x100;
constexpr int kColour24 = 0x01; // laid out like 32 bits

std::uint64_t registers[kRegisters / 16];

std::uint64_t Get(DisplayRegister number) {
    return registers[number / 16];
}

int Field(std::uint64_t value, int first, int count) {
    return static_cast<int>(value >> first & ((1ull << count) - 1));
}

} // namespace

void WriteDisplayRegister(int number, unsigned long long value) {
    if (number >= 0 && number < kRegisters && number % 16 == 0) {
        registers[number / 16] = value;
    }
}

void ResetDisplay() {
    std::memset(registers, 0, sizeof(registers));
}

void ShowDisplay() {
    const std::uint64_t mode = Get(kPmode);
    const bool usesFirst = Field(mode, 0, 1) != 0, usesSecond = Field(mode, 1, 1) != 0;
    if (!usesFirst && !usesSecond) {
        ShowScreen(nullptr, 0, 0);
        return;
    }
    if (usesFirst && usesSecond) {
        LogUnsupported("showing two pictures on top of each other");
    }
    const std::uint64_t source = Get(usesFirst ? kDispFb1 : kDispFb2);
    const std::uint64_t display = Get(usesFirst ? kDisplay1 : kDisplay2);
    const int format = Field(source, 15, 5);
    if (format != kColour32 && format != kColour24) {
        LogUnsupported("showing a picture that isn't 32-bit or 24-bit");
        return;
    }
    const Buffer buffer = {Field(source, 0, 9) * 32, Field(source, 9, 6), kColour32};
    const int left = Field(source, 32, 11), top = Field(source, 43, 11);

    // The size is in the units of the video signal, which shows each pixel several times.
    const int width = (Field(display, 32, 12) + 1) / (Field(display, 23, 4) + 1);
    int height = (Field(display, 44, 11) + 1) / (Field(display, 27, 2) + 1);
    // An interlaced signal shows every second line of the picture, and the others in the next field. In frame mode it
    // shows the same lines in both.
    if ((Get(kSmode2) & 3) == 3) {
        height /= 2;
    }
    if (width == 0 || height == 0) {
        ShowScreen(nullptr, 0, 0);
        return;
    }

    std::vector<unsigned char> pixels(static_cast<std::size_t>(width) * static_cast<std::size_t>(height) * 4);
    unsigned char* to = pixels.data();
    for (int y = 0; y < height; y++) {
        for (int x = 0; x < width; x++, to += 4) {
            const std::uint32_t colour = ReadPixel(buffer, (left + x) % 2048, (top + y) % 2048);
            to[0] = static_cast<unsigned char>(colour);
            to[1] = static_cast<unsigned char>(colour >> 8);
            to[2] = static_cast<unsigned char>(colour >> 16);
            to[3] = 0xFF;
        }
    }
    ShowScreen(pixels.data(), width, height);
}

} // namespace Ps2Host
