#include "game/image.h"

#include <cstdint>
#include <cstring>

#include <SDL3/SDL_log.h>

#include "chainyanker/video.h"

namespace {

// Where the first picture starts, which depends on a byte of the file's header.
constexpr size_t kPicture = 0x10;
constexpr size_t kAlignedPicture = 0x80;
constexpr size_t kPictureHeader = 0x30;

// Kinds of image: each pixel is a number of a colour in the palette.
constexpr int kIndexed4 = 4;
constexpr int kIndexed8 = 5;

uint32_t Read16(const unsigned char* data) {
    return data[0] | static_cast<uint32_t>(data[1]) << 8;
}

uint32_t Read32(const unsigned char* data) {
    return Read16(data) | Read16(data + 2) << 16;
}

} // namespace

// Follows func_0015E0A0, which uploads the picture for the PS2's graphics chip, and what the chip then draws.
const char* Game::DecodeImage(const unsigned char* data, size_t size, Image* image) {
    if (size < kPicture || std::memcmp(data, "TIM2", 4) != 0) {
        return "it isn't a TIM2 file";
    }
    const size_t start = data[5] == 0 ? kPicture : kAlignedPicture;
    if (size < start + kPictureHeader) {
        return "it's incomplete";
    }
    const unsigned char* picture = data + start;
    const uint64_t left = size - start;
    const uint64_t imageSize = Read32(picture + 8);
    const uint64_t headerSize = Read16(picture + 12);
    const int type = picture[0x13];
    const uint32_t width = Read16(picture + 0x14);
    const uint32_t height = Read16(picture + 0x16);
    if (type != kIndexed4 && type != kIndexed8) {
        return "it has no palette, which isn't supported";
    }
    const uint32_t colours = type == kIndexed4 ? 16 : 256;
    const uint64_t pixels = static_cast<uint64_t>(width) * height;
    if (width == 0 || height == 0 || imageSize < (type == kIndexed4 ? (pixels + 1) / 2 : pixels) ||
        headerSize + imageSize + colours * 4 > left) {
        return "it's incomplete";
    }

    const unsigned char* source = picture + headerSize;
    const unsigned char* palette = source + imageSize;
    image->width = static_cast<int>(width);
    image->height = static_cast<int>(height);
    image->pixels.resize(static_cast<size_t>(pixels) * 4);
    for (size_t i = 0; i < pixels; i++) {
        uint32_t colour;
        if (type == kIndexed4) {
            colour = i % 2 == 0 ? source[i / 2] & 0xF : source[i / 2] >> 4;
        } else {
            // The chip reads a palette of 256 in blocks of 8 by 2, so bits 3 and 4 of the number trade places.
            colour = (source[i] & 0xE7) | (source[i] & 0x08) << 1 | (source[i] & 0x10) >> 1;
        }
        const unsigned char* from = palette + colour * 4;
        unsigned char* to = &image->pixels[i * 4];
        std::memcpy(to, from, 3);
        // 0x80 is fully opaque for the chip.
        to[3] = static_cast<unsigned char>(from[3] >= 0x80 ? 0xFF : from[3] * 0xFF / 0x80);
    }
    return nullptr;
}

int Game_ShowImage(const void* data, size_t size) {
    Game::Image image;
    const char* error = Game::DecodeImage(static_cast<const unsigned char*>(data), size, &image);
    if (error) {
        SDL_LogWarn(SDL_LOG_CATEGORY_APPLICATION, "Can't show an image: %s", error);
        return 0;
    }
    ChainYanker::ShowImage(image.pixels.data(), image.width, image.height);
    return 1;
}
