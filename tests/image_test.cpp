// Checks the image decoder on made-up TIM2 files.
#include <cstring>
#include <string>

#include <SDL3/SDL_main.h>

#include "game/image.h"
#include "made_up_game.h"

// Colour i is (i, 2i, 3i), and opaque.
static Bytes Palette(uint32_t colours) {
    Bytes palette;
    for (uint32_t i = 0; i < colours; i++) {
        for (const uint32_t part : {i, i * 2, i * 3, 0x80u}) {
            palette.push_back(static_cast<unsigned char>(part));
        }
    }
    return palette;
}

static bool Decodes(const Bytes& file, Game::Image* image) {
    return Game::DecodeImage(file.data(), file.size(), image) == nullptr;
}

static bool Decodes(const Bytes& file) {
    Game::Image image;
    return Decodes(file, &image);
}

static bool Has(const Game::Image& image, const std::vector<int>& colours) {
    CHECK(image.pixels.size() == colours.size() * 4);
    for (size_t i = 0; i < colours.size(); i++) {
        const int c = colours[i];
        const unsigned char expected[] = {static_cast<unsigned char>(c), static_cast<unsigned char>(c * 2),
                                          static_cast<unsigned char>(c * 3), 0xFF};
        if (std::memcmp(&image.pixels[i * 4], expected, 4) != 0) {
            return false;
        }
    }
    return true;
}

static void Test16Colours() {
    Game::Image image;
    // The low half of a byte comes first, also from one row to the next.
    CHECK(Decodes(MakeImage(4, 3, 2, {0x21, 0x43, 0xF5}, Palette(16)), &image));
    CHECK(image.width == 3 && image.height == 2);
    CHECK(Has(image, {1, 2, 3, 4, 5, 15}));
    CHECK(Decodes(MakeImage(4, 2, 1, {0x98}, Palette(16), true), &image));
    CHECK(Has(image, {8, 9}));
}

static void Test256Colours() {
    Game::Image image;
    // Colours 8 to 15 trade places with 16 to 23 in every 32.
    CHECK(Decodes(MakeImage(5, 5, 2, {0, 7, 8, 15, 16, 23, 24, 31, 40, 255}, Palette(256)), &image));
    CHECK(Has(image, {0, 7, 16, 23, 8, 15, 24, 31, 48, 255}));
}

static void TestOpacity() {
    Bytes palette = Palette(16);
    palette[3] = 0;
    palette[7] = 0x40;
    palette[11] = 0xFF;
    Game::Image image;
    CHECK(Decodes(MakeImage(4, 4, 1, {0x10, 0x32}, palette), &image));
    CHECK(image.pixels[3] == 0 && image.pixels[7] == 0x7F && image.pixels[11] == 0xFF && image.pixels[15] == 0xFF);
}

static void TestDamaged() {
    const Bytes good = MakeImage(5, 2, 2, {1, 2, 3, 4}, Palette(256));
    CHECK(Decodes(good));
    for (const size_t size : {size_t{0}, size_t{15}, size_t{40}, good.size() - 1}) {
        CHECK(!Decodes(Bytes(good.begin(), good.begin() + static_cast<std::ptrdiff_t>(size))));
    }
    const auto changed = [&good](size_t offset, uint32_t value) {
        Bytes bad = good;
        Put32(&bad, offset, value);
        return Decodes(bad);
    };
    CHECK(!changed(0, 0));
    CHECK(!changed(0x10 + 8, 3));             // fewer bytes than pixels
    CHECK(!changed(0x10 + 8, 0xFFFFFFFF));    // more than the file has
    CHECK(!changed(0x10 + 0x14, 0));          // no pixels
    CHECK(!changed(0x10 + 0x14, 0xFFFFFFFF)); // too many
    CHECK(!changed(0x10 + 0x10, 3u << 24));   // no palette
    CHECK(!Decodes(MakeImage(4, 2, 1, {0}, Palette(15))));
    CHECK(!Game_ShowImage("", 0));
}

int main(int, char**) {
    Test16Colours();
    Test256Colours();
    TestOpacity();
    TestDamaged();
    return sFailures ? 1 : 0;
}
