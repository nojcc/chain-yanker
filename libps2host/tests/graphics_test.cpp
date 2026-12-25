// Checks drawing on made-up packets, against values worked out by hand. With a number from 1 to 4 after the case, a
// graphics card draws, in that many times the console's resolution.
#include "ps2host/graphics.h"

#include <algorithm>
#include <cstdint>
#include <cstdlib>
#include <filesystem>
#include <string>
#include <utility>
#include <vector>

#include <SDL3/SDL.h>

#include "graphics/chip.h"
#include "graphics/graphics_card.h"
#include "graphics/memory.h"
#include "ps2host/video.h"
#include "test.h"
#include "test_device.h"

using namespace Ps2Host;

using U64 = std::uint64_t;

// A picture 64 pixels wide at the start of memory, and its depth buffer after 64 rows.
static const Buffer kPicture = {0, 1, kColour32};
static const Buffer kDepth = {64, 1, kDepth32};
static const U64 kNoTest = 1 << 16 | 1 << 17;

static std::uint32_t Read(const Buffer& buffer, int x, int y) {
    FinishDrawing();
    return ReadPixel(buffer, x, y);
}

static void Write(const Buffer& buffer, int x, int y, std::uint32_t value) {
    GetRenderer().BeforeWrite(buffer, {x, y, x + 1, y + 1});
    WritePixel(buffer, x, y, value);
}

static void Start(U64 test = kNoTest) {
    ResetGraphics();
    WriteRegister(kFrame, 1ull << 16);
    WriteRegister(kZbuf, 2);
    WriteRegister(kScissor, 63ull << 16 | 63ull << 48);
    WriteRegister(kXyOffset, 0x7000 | 0x7000ull << 32);
    WriteRegister(kTest, test);
}

static U64 At(double x, double y, U64 z = 0) {
    return static_cast<U64>(0x7000 + x * 16) | static_cast<U64>(0x7000 + y * 16) << 16 | z << 32;
}

static U64 Floats(float a, float b) {
    std::uint32_t words[2];
    std::memcpy(&words[0], &a, 4);
    std::memcpy(&words[1], &b, 4);
    return words[0] | static_cast<U64>(words[1]) << 32;
}

static void Rectangle(std::uint32_t colour, double left, double top, double right, double bottom, U64 z = 0) {
    WriteRegister(kPrim, 6);
    WriteRegister(kRgbaq, colour);
    WriteRegister(kXyz2, At(left, top));
    WriteRegister(kXyz2, At(right, bottom, z));
}

static std::uint32_t PixelAt(int x, int y) {
    return Read(kPicture, x, y);
}

static void TestMemory() {
    // Every pixel of a format has a place of its own, in 8 KB for each page.
    const struct {
        int format, width, height;
        std::uint32_t mask;
    } pages[] = {{kColour32, 64, 32, ~0u},     {kColour24, 64, 32, 0xFFFFFF}, {kColour16, 64, 64, 0xFFFF},
                 {kColour16S, 64, 64, 0xFFFF}, {kIndexed8, 128, 64, 0xFF},    {kIndexed4, 128, 128, 0xF},
                 {kIndexed8H, 64, 32, 0xFF},   {kIndexed4HL, 64, 32, 0xF},    {kIndexed4HH, 64, 32, 0xF},
                 {kDepth32, 64, 32, ~0u},      {kDepth24, 64, 32, 0xFFFFFF},  {kDepth16, 64, 64, 0xFFFF},
                 {kDepth16S, 64, 64, 0xFFFF}};
    for (const auto& page : pages) {
        ClearVideoMemory();
        const Buffer buffer = {32, 4, page.format};
        const int width = page.width * 2, height = page.height * 2;
        const auto value = [&](int x, int y) { return static_cast<std::uint32_t>(x * 7 + y * 13 + x * y) & page.mask; };
        for (int y = 0; y < height; y++) {
            for (int x = 0; x < width; x++) {
                WritePixel(buffer, x, y, value(x, y));
            }
        }
        bool isSame = true;
        for (int y = 0; y < height; y++) {
            for (int x = 0; x < width; x++) {
                isSame = isSame && ReadPixel(buffer, x, y) == value(x, y);
            }
        }
        CHECK(isSame);
    }

    // The same memory in other formats. The first word of a page is the first pixel in 32 bits. In 8 bits its bytes are
    // at (0,0), (4,2), (8,0) and (12,2), and in 4 bits the halves of the first two bytes are at (0,0), (4,2), (8,0)
    // and (12,2).
    ClearVideoMemory();
    WritePixel({0, 1, kColour32}, 0, 0, 0x44332211);
    const Buffer bytes = {0, 2, kIndexed8};
    CHECK(ReadPixel(bytes, 0, 0) == 0x11 && ReadPixel(bytes, 4, 2) == 0x22);
    CHECK(ReadPixel(bytes, 8, 0) == 0x33 && ReadPixel(bytes, 12, 2) == 0x44);
    WritePixel({0, 1, kColour32}, 0, 0, 0x4321);
    const Buffer halves = {0, 2, kIndexed4};
    CHECK(ReadPixel(halves, 0, 0) == 1 && ReadPixel(halves, 4, 2) == 2);
    CHECK(ReadPixel(halves, 8, 0) == 3 && ReadPixel(halves, 12, 2) == 4);
    // The second block is to the right in 32 and 8 bits, and below in 4.
    WritePixel({0, 1, kColour32}, 8, 0, 0x99);
    CHECK(ReadPixel(bytes, 16, 0) == 0x99 && ReadPixel(halves, 0, 16) == 9);
    // A 16-bit depth buffer starts at block 24, which has the pixels from (32,16) on in 32 bits. The first two of its
    // pixels are in different words, and the 9th is in the upper half of the first word.
    const Buffer depth = {0, 1, kDepth16S};
    WritePixel(depth, 0, 0, 0x1234);
    WritePixel(depth, 1, 0, 0x5678);
    WritePixel(depth, 8, 0, 0x9ABC);
    CHECK(ReadPixel({0, 1, kColour32}, 32, 16) == 0x9ABC1234 && ReadPixel({0, 1, kColour32}, 33, 16) == 0x5678);
}

static void TestFormats() {
    ClearVideoMemory();
    const Buffer words = {0, 1, kColour32};
    // Formats with fewer bits in the same place leave the others as they are.
    WritePixel(words, 5, 3, 0x44332211);
    CHECK(ReadPixel({0, 1, kColour24}, 5, 3) == 0x332211 && ReadPixel({0, 1, kIndexed8H}, 5, 3) == 0x44);
    WritePixel({0, 1, kColour24}, 5, 3, 0xFFAABBCC);
    WritePixel({0, 1, kIndexed4HL}, 5, 3, 0x5);
    WritePixel({0, 1, kIndexed4HH}, 5, 3, 0x6);
    CHECK(ReadPixel(words, 5, 3) == 0x65AABBCC);
    WritePixel({0, 1, kIndexed8H}, 5, 3, 0x12);
    CHECK(ReadPixel(words, 5, 3) == 0x12AABBCC);

    // The first 16 pixels of 16 bits are the halves of the first 8 words of a row: the lower ones, then the upper ones.
    // That is what programs use to move opacity and colours around. The second block is to the right in 32 bits, and
    // below in 16.
    for (const int format : {kColour16, kColour16S}) {
        const Buffer halves = {0, 1, format};
        WritePixel(words, 0, 0, 0x44332211);
        WritePixel(words, 7, 1, 0x88776655);
        WritePixel(words, 8, 0, 0x9999);
        CHECK(ReadPixel(halves, 0, 0) == 0x2211 && ReadPixel(halves, 8, 0) == 0x4433);
        CHECK(ReadPixel(halves, 7, 1) == 0x6655 && ReadPixel(halves, 15, 1) == 0x8877);
        CHECK(ReadPixel(halves, 0, 8) == 0x9999);
    }
    // The third block is below in 32 bits. It's to the right in both kinds of 16 bits, and the 16th is in other places.
    WritePixel(words, 0, 8, 0x1111);
    WritePixel(words, 32, 0, 0x2222);
    CHECK(ReadPixel({0, 1, kColour16}, 16, 0) == 0x1111 && ReadPixel({0, 1, kColour16S}, 16, 0) == 0x1111);
    CHECK(ReadPixel({0, 1, kColour16}, 0, 32) == 0x2222 && ReadPixel({0, 1, kColour16S}, 32, 0) == 0x2222);
    // Depth has its blocks in another order: the first one is the 24th.
    WritePixel({0, 1, kDepth24}, 0, 0, 0x123456);
    CHECK(ReadPixel(words, 32, 16) == 0x123456 && ReadPixel({0, 1, kDepth16}, 0, 0) == 0x3456);

    // Of 8 bits, 16-bit pixels have the highest 5, or the highest one of the opacity.
    const Buffer picture = {64, 1, kColour16};
    WriteColour(picture, 0, 0, 0x80FF1008);
    CHECK(ReadPixel(picture, 0, 0) == (0x8000 | 31 << 10 | 2 << 5 | 1) && ReadColour(picture, 0, 0) == 0x80F81008);
    WriteColour(picture, 0, 0, 0x7F070707);
    CHECK(ReadPixel(picture, 0, 0) == 0 && ReadColour({0, 1, kColour24}, 5, 3) == 0x80AABBCC);
}

static void TestSprite() {
    Start();
    Rectangle(0x80332211, 2, 3, 5, 5);
    CHECK(PixelAt(2, 3) == 0x80332211 && PixelAt(4, 4) == 0x80332211);
    CHECK(PixelAt(1, 3) == 0 && PixelAt(5, 3) == 0 && PixelAt(2, 2) == 0 && PixelAt(2, 5) == 0);

    // A pixel is drawn if its top left corner is inside, whichever way round the corners are.
    Rectangle(0xFF, 12.5, 10, 9.5, 8);
    CHECK(PixelAt(9, 8) == 0 && PixelAt(10, 8) == 0xFF && PixelAt(12, 9) == 0xFF && PixelAt(13, 9) == 0);

    // Only what is inside the area to draw in, and only the bits that aren't masked.
    WriteRegister(kScissor, 20ull | 21ull << 16 | 30ull << 32 | 30ull << 48);
    WriteRegister(kFrame, 1ull << 16 | 0xFF00ull << 32);
    Rectangle(0x445566, 0, 0, 64, 64);
    CHECK(PixelAt(19, 30) == 0 && PixelAt(20, 30) == 0x440066 && PixelAt(21, 30) == 0x440066 && PixelAt(22, 30) == 0);
    CHECK(PixelAt(20, 29) == 0 && PixelAt(20, 31) == 0);

    // XYZ3 adds a corner without drawing.
    Start();
    WriteRegister(kPrim, 6);
    WriteRegister(kRgbaq, 0x77);
    WriteRegister(kXyz3, At(0, 0));
    WriteRegister(kXyz3, At(4, 4));
    CHECK(PixelAt(0, 0) == 0);
    WriteRegister(kXyz3, At(0, 0));
    WriteRegister(kXyz2, At(4, 4));
    CHECK(PixelAt(0, 0) == 0x77 && PixelAt(3, 3) == 0x77);
}

static void TestDepth() {
    Start(1 << 16 | 2 << 17); // as near or nearer
    Rectangle(1, 0, 0, 2, 1, 100);
    Rectangle(2, 1, 0, 3, 1, 99);
    CHECK(PixelAt(0, 0) == 1 && PixelAt(1, 0) == 1 && PixelAt(2, 0) == 2);
    CHECK(Read(kDepth, 1, 0) == 100 && Read(kDepth, 2, 0) == 99);
    Rectangle(3, 0, 0, 1, 1, 100);
    CHECK(PixelAt(0, 0) == 3);
    WriteRegister(kTest, 1 << 16 | 3 << 17); // nearer
    Rectangle(4, 0, 0, 1, 1, 100);
    CHECK(PixelAt(0, 0) == 3);
    WriteRegister(kZbuf, 2 | 1ull << 32); // leaves the depth as it is
    Rectangle(5, 0, 0, 1, 1, 0xFFFFFFFF);
    CHECK(PixelAt(0, 0) == 5 && Read(kDepth, 0, 0) == 100);
    WriteRegister(kTest, 1 << 16); // never
    Rectangle(6, 0, 0, 1, 1, 0xFFFFFFFF);
    CHECK(PixelAt(0, 0) == 5);
}

// A depth buffer of 16 bits holds nothing nearer than 0xFFFF, and one of 24 bits nothing nearer than 0xFFFFFF.
static void TestShortDepth() {
    for (const int format : {kDepth16, kDepth16S, kDepth24}) {
        const std::uint32_t most = format == kDepth24 ? 0xFFFFFF : 0xFFFF;
        Start(1 << 16 | 2 << 17);
        WriteRegister(kZbuf, 2 | static_cast<U64>(format & 0xF) << 24);
        const Buffer depth = {64, 1, format};
        Rectangle(1, 0, 0, 2, 1, most);
        Rectangle(2, 1, 0, 3, 1, 0x1234567);
        CHECK(PixelAt(0, 0) == 1 && PixelAt(1, 0) == 2 && PixelAt(2, 0) == 2);
        CHECK(Read(depth, 0, 0) == most && Read(depth, 2, 0) == most);
        Rectangle(3, 0, 0, 3, 1, most - 1);
        CHECK(PixelAt(0, 0) == 1 && PixelAt(2, 0) == 2);
    }
}

static std::uint32_t Rgba(std::uint32_t r, std::uint32_t g, std::uint32_t b, std::uint32_t a) {
    return r | g << 8 | b << 16 | a << 24;
}

// What a colour of (200, 10, 100) becomes on top of (100, 50, 200).
static std::uint32_t Mix(U64 alpha, std::uint32_t opacity, std::uint32_t opacityBefore = 0) {
    Rectangle(Rgba(100, 50, 200, opacityBefore), 0, 0, 1, 1);
    WriteRegister(kAlpha, alpha);
    WriteRegister(kPrim, 6 | 1 << 6);
    WriteRegister(kRgbaq, Rgba(200, 10, 100, opacity));
    WriteRegister(kXyz2, At(0, 0));
    WriteRegister(kXyz2, At(1, 1));
    return PixelAt(0, 0);
}

static void TestBlend() {
    Start();
    // (new - old) * opacity + old, where an opacity of 0x80 is 1. Halves of an odd number round down.
    CHECK(Mix(0x44, 0) == Rgba(100, 50, 200, 0));
    CHECK(Mix(0x44, 0x40) == Rgba(150, 30, 150, 0x40));
    CHECK(Mix(0x44, 0x80) == Rgba(200, 10, 100, 0x80));
    CHECK(Mix(0x44, 1) == Rgba(100, 49, 199, 1));
    // Past 1 it goes on, up to the ends: 100 * 255 / 128 is 199, and 40 and 100 are too much to take away.
    CHECK(Mix(0x44, 0xFF) == Rgba(255, 0, 0, 0xFF));
    // old * 1 + new, then old - new, with the opacity from the register.
    CHECK(Mix(0x8000000029, 0) == Rgba(255, 60, 255, 0));
    CHECK(Mix(0x80000000A1, 0) == Rgba(0, 40, 100, 0));
    // The opacity in the picture: 0x20 is a quarter.
    CHECK(Mix(0x54, 0, 0x20) == Rgba(125, 40, 175, 0));
    // Without limits, only the lowest 8 bits stay: 300 is 44.
    WriteRegister(kColClamp, 0);
    CHECK(Mix(0x8000000029, 0) == Rgba(44, 60, 44, 0));
    WriteRegister(kColClamp, 1);
    // Only colours whose opacity has the highest bit.
    WriteRegister(kPabe, 1);
    CHECK(Mix(0x8000000029, 0x7F) == Rgba(200, 10, 100, 0x7F));
    CHECK(Mix(0x8000000029, 0x80) == Rgba(255, 60, 255, 0x80));
    // Bits that stay as they are don't take part.
    WriteRegister(kPabe, 0);
    Rectangle(Rgba(100, 50, 200, 7), 0, 0, 1, 1);
    WriteRegister(kFrame, 1ull << 16 | 0xFF00FF00ull << 32);
    WriteRegister(kAlpha, 0x8000000029);
    WriteRegister(kPrim, 6 | 1 << 6);
    WriteRegister(kRgbaq, Rgba(1, 2, 3, 4));
    WriteRegister(kXyz2, At(0, 0));
    WriteRegister(kXyz2, At(1, 1));
    CHECK(PixelAt(0, 0) == Rgba(101, 50, 203, 7));
}

// Pictures with fewer than 32 bits a pixel.
static void TestShortColour() {
    Start();
    const Buffer picture = {0, 1, kColour16};
    WriteRegister(kFrame, 1ull << 16 | static_cast<U64>(kColour16) << 24);
    Rectangle(Rgba(0xFF, 0x47, 0x10, 0x80), 0, 0, 2, 1);
    CHECK(Read(picture, 0, 0) == (0x8000 | 2 << 10 | 8 << 5 | 31) && Read(picture, 2, 0) == 0);
    // What was cut off isn't there when something is mixed with it: half of 0x40 and 0x20 is 0x30.
    WriteRegister(kAlpha, 0x44);
    WriteRegister(kPrim, 6 | 1 << 6);
    WriteRegister(kRgbaq, Rgba(0xFF, 0x20, 0x10, 0x40));
    WriteRegister(kXyz2, At(0, 0));
    WriteRegister(kXyz2, At(1, 1));
    CHECK(Read(picture, 0, 0) == (2 << 10 | 6 << 5 | 31));
    // The mask is for 32-bit colours: this one leaves blue, the highest 2 bits of green and the opacity to change.
    WriteRegister(kFrame, 1ull << 16 | static_cast<U64>(kColour16) << 24 | 0x3FFFull << 32);
    Rectangle(Rgba(0, 0xF8, 0xF8, 0x80), 1, 0, 2, 1);
    CHECK(Read(picture, 1, 0) == (0x8000 | 31 << 10 | (24 | 0) << 5 | 31));

    // 24 bits leave the highest 8 of memory, and count as opaque.
    Start();
    Rectangle(0x12000000, 0, 0, 2, 1);
    WriteRegister(kFrame, 1ull << 16 | static_cast<U64>(kColour24) << 24);
    Rectangle(Rgba(100, 50, 200, 0xFF), 0, 0, 2, 1);
    CHECK(PixelAt(0, 0) == Rgba(100, 50, 200, 0x12));
    WriteRegister(kAlpha, 0x54); // the opacity in the picture
    WriteRegister(kPrim, 6 | 1 << 6);
    WriteRegister(kRgbaq, Rgba(1, 2, 3, 0));
    WriteRegister(kXyz2, At(0, 0));
    WriteRegister(kXyz2, At(1, 1));
    CHECK(PixelAt(0, 0) == Rgba(1, 2, 3, 0x12));
}

// The highest bit of the opacity in the picture can decide what is drawn, and can always be set.
static void TestMarks() {
    Start();
    Rectangle(0x80000000, 0, 0, 1, 1);
    Rectangle(0x7F000000, 1, 0, 2, 1);
    WriteRegister(kTest, kNoTest | 1 << 14 | 1 << 15); // only where it's set
    Rectangle(0x80000001, 0, 0, 2, 1, 5);
    CHECK(PixelAt(0, 0) == 0x80000001 && PixelAt(1, 0) == 0x7F000000);
    CHECK(Read(kDepth, 0, 0) == 5 && Read(kDepth, 1, 0) == 0);
    WriteRegister(kTest, kNoTest | 1 << 14); // only where it's clear
    Rectangle(2, 0, 0, 2, 1);
    CHECK(PixelAt(0, 0) == 0x80000001 && PixelAt(1, 0) == 2);
    // Every pixel passes in 24 bits.
    WriteRegister(kFrame, 1ull << 16 | static_cast<U64>(kColour24) << 24);
    Rectangle(3, 0, 0, 1, 1);
    CHECK(PixelAt(0, 0) == 0x80000003);
    Start();
    WriteRegister(kFba, 1);
    Rectangle(0x01000004, 0, 0, 1, 1);
    CHECK(PixelAt(0, 0) == 0x81000004);
}

static void DrawCorners(int shape, std::uint32_t colour, const std::vector<U64>& corners) {
    WriteRegister(kPrim, static_cast<U64>(shape));
    WriteRegister(kRgbaq, colour);
    for (const U64 corner : corners) {
        WriteRegister(kXyz2, corner);
    }
}

// How many pixels of the picture have each colour from 0 to 3.
static std::vector<int> Count() {
    std::vector<int> counts(4);
    for (int y = 0; y < 64; y++) {
        for (int x = 0; x < 64; x++) {
            counts[PixelAt(x, y) & 3]++;
        }
    }
    return counts;
}

static void TestTriangle() {
    // The rows have 4, 3, 2 and 1 pixels, whichever way round the corners are. The slope itself isn't inside.
    for (const auto& corners : {std::vector{At(0, 0), At(4, 0), At(0, 4)}, {At(0, 0), At(0, 4), At(4, 0)}}) {
        Start();
        DrawCorners(3, 1, corners);
        CHECK(Count()[1] == 10 && PixelAt(3, 0) == 1 && PixelAt(4, 0) == 0 && PixelAt(1, 2) == 1 && PixelAt(2, 2) == 0);
    }

    // Two triangles that share an edge draw each pixel of a rectangle once: adding 1 gives 1 everywhere.
    const auto adds = [](int shape, const std::vector<U64>& corners) {
        Start();
        WriteRegister(kAlpha, 0x8000000029);
        DrawCorners(shape | 1 << 6, 1, corners);
        return Count()[1];
    };
    CHECK(adds(4, {At(1, 2), At(9, 2), At(1, 7), At(9, 7)}) == 40 && Count()[2] == 0);
    CHECK(PixelAt(1, 2) == 1 && PixelAt(8, 6) == 1 && PixelAt(9, 6) == 0 && PixelAt(8, 7) == 0);
    CHECK(adds(5, {At(1, 2), At(9, 2), At(9, 7), At(1, 7)}) == 40 && Count()[2] == 0);
    // Separate ones start again after three corners.
    CHECK(adds(3, {At(0, 0), At(4, 0), At(0, 4), At(20, 20), At(24, 20), At(20, 24), At(0, 0), At(9, 9)}) == 20);

    // A corner written to a register that doesn't draw still counts for the next triangle.
    Start();
    WriteRegister(kPrim, 4);
    WriteRegister(kRgbaq, 1);
    WriteRegister(kXyz3, At(0, 0));
    WriteRegister(kXyz3, At(4, 0));
    WriteRegister(kXyz3, At(0, 4));
    CHECK(Count()[1] == 0);
    WriteRegister(kXyz2, At(4, 4));
    CHECK(Count()[1] == 6 && PixelAt(3, 3) == 1 && PixelAt(0, 0) == 0);

    // The depth goes evenly from corner to corner, and only the area to draw in changes.
    Start();
    WriteRegister(kScissor, 2 | 5ull << 16 | 63ull << 48);
    DrawCorners(3, 1, {At(0, 0, 0), At(16, 0, 160), At(0, 16, 0)});
    CHECK(Read(kDepth, 4, 0) == 40 && Read(kDepth, 5, 3) == 50);
    CHECK(PixelAt(1, 0) == 0 && PixelAt(2, 0) == 1 && PixelAt(5, 0) == 1 && PixelAt(6, 0) == 0);
}

struct Corner {
    double x, y;
    std::uint32_t colour;
    std::uint32_t fog = 0xFF;
};

// Draws with a colour and fog for each corner.
static void DrawColours(int prim, const std::vector<Corner>& corners) {
    WriteRegister(kPrim, static_cast<U64>(prim));
    for (const Corner& corner : corners) {
        WriteRegister(kRgbaq, corner.colour);
        WriteRegister(kXyzf2, At(corner.x, corner.y, static_cast<U64>(corner.fog) << 24));
    }
}

static void TestShading() {
    // Over 16 pixels, red goes up by 10 to the right, green by 5 down, blue by 2 in both, and opacity goes down by 8.
    const std::vector<Corner> corners = {
        {0, 0, Rgba(0, 0, 0, 0x80)}, {16, 0, Rgba(160, 0, 32, 0x80)}, {0, 16, Rgba(0, 80, 32, 0)}};
    for (const auto& order : {std::vector{0, 1, 2}, {2, 0, 1}, {0, 2, 1}}) {
        Start();
        DrawColours(3 | 1 << 3,
                    {corners[static_cast<std::size_t>(order[0])], corners[static_cast<std::size_t>(order[1])],
                     corners[static_cast<std::size_t>(order[2])]});
        CHECK(PixelAt(0, 0) == Rgba(0, 0, 0, 0x80) && PixelAt(4, 2) == Rgba(40, 10, 12, 112));
        CHECK(PixelAt(15, 0) == Rgba(150, 0, 30, 0x80) && PixelAt(0, 15) == Rgba(0, 75, 30, 8));
    }
    // Without a colour for each corner, it's the last one's.
    Start();
    DrawColours(3, corners);
    CHECK(PixelAt(4, 2) == Rgba(0, 80, 32, 0));
    // A size that can't be divided evenly gives whole numbers all the same.
    Start();
    DrawColours(4 | 1 << 3, {{0, 0, 0}, {10, 0, 70}, {0, 10, 0}, {10, 10, 70}});
    for (int i = 0; i < 10; i++) {
        CHECK(PixelAt(i, 0) == static_cast<std::uint32_t>(i * 7) && PixelAt(i, 9) == PixelAt(i, 0));
    }
}

static void TestFog() {
    // It leaves 0x80 / 0x100 of the colour, and adds 0x7F / 0x100 of its own.
    Start();
    WriteRegister(kFogCol, Rgba(40, 80, 200, 0));
    const std::uint32_t colour = Rgba(200, 100, 50, 0x12);
    DrawColours(6 | 1 << 5, {{0, 0, colour, 0}, {1, 1, colour, 0x80}});
    CHECK(PixelAt(0, 0) == Rgba(100 + 19, 50 + 39, 25 + 99, 0x12));
    // From one end to the other. The highest number leaves the colour as it is.
    DrawColours(6 | 1 << 5, {{0, 0, colour}, {1, 1, colour, 0}});
    CHECK(PixelAt(0, 0) == Rgba(39, 79, 199, 0x12));
    DrawColours(6 | 1 << 5, {{0, 0, colour, 0}, {1, 1, colour, 0xFF}});
    CHECK(PixelAt(0, 0) == colour);
    // It changes evenly, also if the colour doesn't: half of the way it leaves 0x80.
    DrawColours(3 | 1 << 5, {{0, 0, 0, 0xFF}, {16, 0, 0, 1}, {0, 16, colour, 0xFF}});
    CHECK(PixelAt(8, 0) == Rgba(100 + 19, 50 + 39, 25 + 99, 0x12) && PixelAt(0, 0) == colour);

    // A corner without fog of its own has what the register says. A packet has both in other places.
    WriteRegister(kFog, 0x80ull << 56);
    WriteRegister(kPrim, 6 | 1 << 5);
    WriteRegister(kRgbaq, colour);
    WriteRegister(kXyz2, At(2, 20));
    WriteRegister(kXyz2, At(3, 21));
    CHECK(PixelAt(2, 20) == Rgba(100 + 19, 50 + 39, 25 + 99, 0x12));
    const auto place = [](int x, int y) {
        return static_cast<U64>(0x7000 + x * 16) | static_cast<U64>(0x7000 + y * 16) << 32;
    };
    alignas(16) const U64 packet[] = {2 | 1ull << 60,
                                      0xE,
                                      6 | 1 << 5,
                                      kPrim,
                                      colour,
                                      kRgbaq,
                                      1 | 3ull << 60,
                                      0x44A, // fog, then two corners
                                      0,
                                      0,
                                      place(4, 20),
                                      0xFFull << 36,
                                      place(5, 21),
                                      0x80ull << 36,
                                      1 | 3ull << 60,
                                      0x55A,
                                      0,
                                      0x80ull << 36,
                                      place(6, 20),
                                      0,
                                      place(7, 21),
                                      0};
    SendPacket(packet, sizeof(packet) / 16);
    CHECK(PixelAt(4, 20) == PixelAt(2, 20) && PixelAt(6, 20) == PixelAt(2, 20) && PixelAt(5, 20) == 0);
}

static void TestLines() {
    // A line has a pixel in each column that it crosses, without the one that it ends in.
    Start();
    DrawCorners(1, 1, {At(2, 3), At(7, 3)});
    CHECK(Count()[1] == 5 && PixelAt(2, 3) == 1 && PixelAt(6, 3) == 1);
    Start();
    DrawCorners(1, 1, {At(7, 3), At(2, 3)});
    CHECK(Count()[1] == 5 && PixelAt(7, 3) == 1 && PixelAt(3, 3) == 1);
    Start();
    DrawCorners(1, 1, {At(0, 0), At(4, 4)});
    CHECK(Count()[1] == 4 && PixelAt(0, 0) == 1 && PixelAt(1, 1) == 1 && PixelAt(3, 3) == 1);
    // A steep one has a pixel in each row: 2 to the right in 6 down.
    Start();
    DrawCorners(1, 1, {At(10, 0), At(12, 6)});
    CHECK(Count()[1] == 6);
    const int columns[] = {10, 10, 11, 11, 11, 12};
    for (int y = 0; y < 6; y++) {
        CHECK(PixelAt(columns[y], y) == 1);
    }
    // The lines of a strip draw each pixel once: adding 1 gives 1 everywhere.
    Start();
    WriteRegister(kAlpha, 0x8000000029);
    DrawCorners(2 | 1 << 6, 1, {At(0, 10), At(4, 10), At(4, 13), At(0, 13), At(0, 10)});
    CHECK(Count()[1] == 14 && Count()[2] == 0);
    // Separate ones start again after two corners.
    Start();
    DrawCorners(1, 1, {At(0, 0), At(4, 0), At(4, 9), At(6, 9), At(20, 20)});
    CHECK(Count()[1] == 6);

    // The colour and the depth go evenly from one end to the other.
    Start();
    WriteRegister(kPrim, 1 | 1 << 3);
    WriteRegister(kRgbaq, 0);
    WriteRegister(kXyz2, At(0, 5, 1000));
    WriteRegister(kRgbaq, Rgba(160, 80, 0, 0x80));
    WriteRegister(kXyz2, At(16, 5, 2600));
    CHECK(PixelAt(4, 5) == Rgba(40, 20, 0, 0x20) && Read(kDepth, 4, 5) == 1400);

    // A point is the nearest pixel. A half goes to the left and up.
    Start();
    DrawCorners(0, 1, {At(5, 5), At(8.5, 7.4375), At(11.5625, 9)});
    CHECK(Count()[1] == 3 && PixelAt(5, 5) == 1 && PixelAt(8, 7) == 1 && PixelAt(12, 9) == 1);
}

// Copies an image of 4 or 8 bits a pixel to unit 0x100, and a palette to 0x200 in which colour i is (i, 2i, 3i, 0x80).
static void CopyTexture(int format, int width, int height, const std::vector<U64>& data) {
    WriteRegister(kBitBltBuf, 0x100ull << 32 | 2ull << 48 | static_cast<U64>(format) << 56);
    WriteRegister(kTrxPos, 0);
    WriteRegister(kTrxReg, static_cast<U64>(width) | static_cast<U64>(height) << 32);
    WriteRegister(kTrxDir, 0);
    for (const U64 each : data) {
        WriteRegister(kHwReg, each);
    }
    const int colours = format == kIndexed8 ? 256 : 16;
    for (int i = 0; i < colours; i++) {
        // Colours 8 to 15 are in the second row, and 16 to 23 to the right of the first 8.
        const int x = i % 8 + (i & 16 ? 8 : 0), y = i / 32 * 2 + (i & 8 ? 1 : 0);
        Write({0x200, 1, kColour32}, x, y,
              static_cast<std::uint32_t>(i | (i * 2 & 0xFF) << 8 | (i * 3 & 0xFF) << 16 | 0x80 << 24));
    }
}

// TEX0 for a texture of 16 by 16.
static U64 Texture(int format, int function = 0) {
    return 0x100 | 2ull << 14 | static_cast<U64>(format) << 20 | 4ull << 26 | 4ull << 30 | 1ull << 34 |
           static_cast<U64>(function) << 35 | 0x200ull << 37 | 1ull << 61;
}

static std::uint32_t Colour(std::uint32_t i) {
    return i | (i * 2 & 0xFF) << 8 | (i * 3 & 0xFF) << 16 | 0x80000000;
}

static void Textured(double left, double top, double right, double bottom, U64 from, U64 to, std::uint32_t colour) {
    WriteRegister(kPrim, 6 | 1 << 4);
    WriteRegister(kRgbaq, colour | Floats(0, 1));
    WriteRegister(kSt, from);
    WriteRegister(kXyz3, At(left, top));
    WriteRegister(kSt, to);
    WriteRegister(kXyz2, At(right, bottom));
}

static void TestTexture() {
    Start();
    // Row 0 is 0 to 15, and row 1 is 15 to 0. The lowest half of a byte comes first.
    CopyTexture(kIndexed4, 16, 2, {0xFEDCBA9876543210, 0x0123456789ABCDEF});
    WriteRegister(kTex0, Texture(kIndexed4));
    Textured(10, 20, 14, 21, Floats(1.0f / 16, 1.0f / 16), Floats(5.0f / 16, 2.0f / 16), 0x80808080);
    for (int i = 0; i < 4; i++) {
        CHECK(PixelAt(10 + i, 20) == Colour(static_cast<std::uint32_t>(14 - i)));
    }
    // Twice as large, in half the brightness, then as it is whatever the colour.
    Textured(0, 0, 8, 2, Floats(2.0f / 16, 0), Floats(6.0f / 16, 1.0f / 16), 0x80404040);
    CHECK(PixelAt(0, 0) == 0x80030201 && PixelAt(1, 1) == 0x80030201 && PixelAt(2, 0) == 0x80040301);
    WriteRegister(kTex0, Texture(kIndexed4, 1));
    Textured(0, 0, 8, 2, Floats(2.0f / 16, 0), Floats(6.0f / 16, 1.0f / 16), 0x80404040);
    CHECK(PixelAt(0, 0) == Colour(2) && PixelAt(7, 1) == Colour(5));

    // The other way to give a position in the texture is in sixteenths of its pixels.
    WriteRegister(kPrim, 6 | 1 << 4 | 1 << 8);
    WriteRegister(kUv, 7 * 16);
    WriteRegister(kXyz3, At(30, 0));
    WriteRegister(kUv, 9 * 16 | 16 << 16);
    WriteRegister(kXyz2, At(32, 1));
    CHECK(PixelAt(30, 0) == Colour(7) && PixelAt(31, 0) == Colour(8));

    // Past the edge a texture repeats, or its last pixel goes on.
    Textured(0, 5, 2, 6, Floats(15.0f / 16, 0), Floats(17.0f / 16, 1.0f / 16), 0x80808080);
    CHECK(PixelAt(0, 5) == Colour(15) && PixelAt(1, 5) == Colour(0));
    WriteRegister(kClamp, 1 | 1 << 2);
    Textured(0, 5, 2, 6, Floats(15.0f / 16, 0), Floats(17.0f / 16, 1.0f / 16), 0x80808080);
    CHECK(PixelAt(1, 5) == Colour(15));
}

// Copies an image to unit 0x100, whose rows are 128 pixels apart.
static void CopyImage(int format, int width, int height, const std::vector<U64>& data) {
    WriteRegister(kBitBltBuf, 0x100ull << 32 | 2ull << 48 | static_cast<U64>(format) << 56);
    WriteRegister(kTrxPos, 0);
    WriteRegister(kTrxReg, static_cast<U64>(width) | static_cast<U64>(height) << 32);
    WriteRegister(kTrxDir, 0);
    for (const U64 each : data) {
        WriteRegister(kHwReg, each);
    }
}

// Textures with less than 32 bits a pixel, but no palette.
static void TestTextureFormats() {
    // What opacity they get: 0x20 without the bit for it, 0x60 with it, and none for black if that is asked for.
    const U64 opacity = 0x20 | 0x60ull << 32, transparent = opacity | 1 << 15;
    for (const int format : {kColour16, kColour16S, kDepth16, kDepth16S}) {
        Start();
        CopyImage(format, 4, 1, {0x8000'0000'FC1F'03E0});
        WriteRegister(kTex0, Texture(format, 1));
        for (const U64 texa : {opacity, transparent}) {
            WriteRegister(kTexa, texa);
            Textured(0, 0, 4, 1, 0, Floats(4.0f / 16, 1.0f / 16), 0);
            CHECK(PixelAt(0, 0) == 0x2000F800 && PixelAt(1, 0) == 0x60F800F8);
            CHECK(PixelAt(2, 0) == (texa == opacity ? 0x20000000 : 0) && PixelAt(3, 0) == 0x60000000);
        }
    }
    for (const int format : {kColour24, kDepth24}) {
        Start();
        // Pixels of 3 bytes don't end where the 8 bytes do. The next row starts right after the last one.
        CopyImage(format, 3, 2, {0x3222'1211'1002'0100, 0x4544'4342'4100'0000, 0x5352});
        WriteRegister(kTexa, transparent);
        WriteRegister(kTex0, Texture(format, 1));
        Textured(0, 0, 3, 2, 0, Floats(3.0f / 16, 2.0f / 16), 0);
        CHECK(PixelAt(0, 0) == 0x20020100 && PixelAt(1, 0) == 0x20121110 && PixelAt(2, 0) == 0x20003222);
        CHECK(PixelAt(0, 1) == 0x20410000 && PixelAt(1, 1) == 0x20444342 && PixelAt(2, 1) == 0x20535245);
    }
}

// The numbers of a palette in the highest bits of 32-bit pixels, below which is something else.
static void TestUpperBits() {
    Start();
    CopyTexture(kIndexed8, 0, 0, {}); // only the palette
    for (int x = 0; x < 4; x++) {
        Write({0x100, 2, kColour32}, x, 0, 0x34ABCDEF);
    }
    CopyImage(kIndexed8H, 2, 1, {0xFF07});
    CopyImage(kIndexed4HL, 1, 1, {0xE});
    CHECK(Read({0x100, 2, kColour32}, 0, 0) == 0x0EABCDEF && Read({0x100, 2, kColour32}, 1, 0) == 0xFFABCDEF);
    CopyImage(kIndexed4HH, 1, 1, {0x9});
    const struct {
        int format;
        std::uint32_t expected[3];
    } textures[] = {{kIndexed8H, {0x9E, 0xFF, 0x34}}, {kIndexed4HL, {0xE, 0xF, 4}}, {kIndexed4HH, {9, 0xF, 3}}};
    for (const auto& texture : textures) {
        WriteRegister(kTex0, Texture(texture.format, 1));
        Textured(0, 0, 4, 1, 0, Floats(4.0f / 16, 1.0f / 16), 0);
        for (int x = 0; x < 3; x++) {
            CHECK(PixelAt(x, 0) == Colour(texture.expected[x]));
        }
    }
}

// A 32-bit texture of 16 by 16 in which red goes up by 16 for each column, and green for each row.
static void SlopeTexture() {
    for (int y = 0; y < 16; y++) {
        for (int x = 0; x < 16; x++) {
            Write({0x100, 2, kColour32}, x, y, static_cast<std::uint32_t>(x * 16 | y * 16 << 8) | 0x80000000);
        }
    }
    WriteRegister(kTex0, Texture(kColour32));
}

// Only a part of a texture can repeat, or have ends that go on.
static void TestRegion() {
    Start();
    SlopeTexture();
    const auto row = [](U64 clamp) {
        WriteRegister(kClamp, clamp);
        Textured(0, 0, 16, 1, Floats(0, 4.0f / 16), Floats(1, 5.0f / 16), 0x80808080);
        std::vector<int> columns;
        for (int x = 0; x < 16; x++) {
            columns.push_back(static_cast<int>(PixelAt(x, 0) >> 4 & 0xF));
        }
        return columns;
    };
    // From 3 to 9, then the lowest 2 bits after 8.
    CHECK(row(2 | 3 << 4 | 9 << 14) == (std::vector{3, 3, 3, 3, 4, 5, 6, 7, 8, 9, 9, 9, 9, 9, 9, 9}));
    CHECK(row(3 | 3 << 4 | 8 << 14) == (std::vector{8, 9, 10, 11, 8, 9, 10, 11, 8, 9, 10, 11, 8, 9, 10, 11}));
    // The other direction: row 4 becomes 7, and then 12.
    row(2 << 2 | 7ull << 24 | 9ull << 34);
    CHECK((PixelAt(0, 0) >> 12 & 0xF) == 7);
    row(3 << 2 | 7ull << 24 | 8ull << 34);
    CHECK((PixelAt(0, 0) >> 12 & 0xF) == 12);
    // A part can be larger than the size says.
    Write({0x100, 2, kColour32}, 20, 4, 0x800040B0);
    WriteRegister(kClamp, 2 | 20 << 4 | 20 << 14);
    Textured(0, 0, 1, 1, Floats(0, 4.0f / 16), Floats(1.0f / 16, 5.0f / 16), 0x80808080);
    CHECK(PixelAt(0, 0) == 0x800040B0);
}

// A shape that draws over its own texture gets it as it was before.
static void TestOwnTexture() {
    Start();
    for (int x = 0; x < 8; x++) {
        Rectangle(static_cast<std::uint32_t>(x + 1), x, 0, x + 1, 1);
    }
    const auto move = [](int format, int from, int to, int width) {
        WriteRegister(kTex0,
                      1ull << 14 | static_cast<U64>(format) << 20 | 6ull << 26 | 6ull << 30 | 1ull << 34 | 1ull << 35);
        WriteRegister(kPrim, 6 | 1 << 4 | 1 << 8);
        WriteRegister(kUv, static_cast<U64>(from * 16));
        WriteRegister(kXyz2, At(to, 0));
        WriteRegister(kUv, static_cast<U64>((from + width) * 16) | 16 << 16);
        WriteRegister(kXyz2, At(to + width, 1));
    };
    move(kColour32, 0, 1, 7);
    for (int x = 1; x < 8; x++) {
        CHECK(PixelAt(x, 0) == static_cast<std::uint32_t>(x));
    }
    // In 16 bits, 8 pixels to the right are the upper halves of the same 8 words. With only the highest 8 bits of each
    // half left to change, green becomes the opacity.
    Start();
    Rectangle(Rgba(0x11, 0xA7, 0x33, 0x44), 0, 0, 8, 1);
    WriteRegister(kFrame, 1ull << 16 | static_cast<U64>(kColour16) << 24 | 0x3FFFull << 32);
    WriteRegister(kTexa, 0x80ull << 32);
    move(kColour16, 0, 8, 8);
    CHECK(PixelAt(0, 0) == Rgba(0x11, 0xA7, 0x33, 0xA7) && PixelAt(7, 0) == PixelAt(0, 0));
}

static void TestSmooth() {
    // One pixel, from a place in the texture. The middles of its pixels are at a half.
    const auto at = [](double u, double v, float q = 1) {
        const float s = static_cast<float>(u / 16) * q, t = static_cast<float>(v / 16) * q;
        WriteRegister(kPrim, 6 | 1 << 4);
        WriteRegister(kRgbaq, 0x80808080 | Floats(0, q));
        WriteRegister(kSt, Floats(s, t));
        WriteRegister(kXyz3, At(0, 0));
        WriteRegister(kXyz2, At(1, 1));
        return PixelAt(0, 0);
    };
    Start();
    SlopeTexture();
    CHECK(at(4.75, 2.5) == 0x80002040);
    WriteRegister(kTex1, 1 << 5 | 1 << 6);
    CHECK(at(4.5, 2.5) == 0x80002040);
    CHECK(at(4.75, 2.5) == 0x80002044 && at(5, 2.5) == 0x80002048 && at(5.25, 3) == 0x8000284C);
    // At the edge it mixes with the other side, unless the texture doesn't repeat.
    CHECK(at(0, 2.5) == 0x80002078);
    WriteRegister(kClamp, 1 | 1 << 2);
    CHECK(at(0, 2.5) == 0x80002000 && at(16, 2.5) == 0x800020F0);

    // Only where the texture looks larger than it is, which is where Q is at least 1.
    WriteRegister(kTex1, 1 << 5);
    CHECK(at(5, 2.5) == 0x80002048 && at(5, 2.5, 0.5f) == 0x80002050);
    // Only where it looks smaller.
    WriteRegister(kTex1, 1 << 6);
    CHECK(at(5, 2.5) == 0x80002050 && at(5, 2.5, 0.5f) == 0x80002048);
    // K moves the limit: 1 makes it 2, and -1 makes it a half.
    WriteRegister(kTex1, 1 << 5 | 16ull << 32);
    CHECK(at(5, 2.5) == 0x80002050 && at(5, 2.5, 2) == 0x80002048);
    WriteRegister(kTex1, 1 << 5 | 0xFF0ull << 32);
    CHECK(at(5, 2.5, 0.5f) == 0x80002048 && at(5, 2.5, 0.25f) == 0x80002050);
    // Or K alone decides.
    WriteRegister(kTex1, 1 | 1 << 5);
    CHECK(at(5, 2.5, 0.5f) == 0x80002048);
    WriteRegister(kTex1, 1 | 1 << 5 | 1ull << 32);
    CHECK(at(5, 2.5) == 0x80002050);
}

static void TestTexturedTriangle() {
    struct TexturedCorner {
        double x, y;
        float s, t, q;
    };
    const auto strip = [](std::uint32_t colour, const std::vector<TexturedCorner>& corners) {
        WriteRegister(kPrim, 4 | 1 << 4);
        for (const TexturedCorner& corner : corners) {
            WriteRegister(kRgbaq, colour | Floats(0, corner.q));
            WriteRegister(kSt, Floats(corner.s * corner.q, corner.t * corner.q));
            WriteRegister(kXyz2, At(corner.x, corner.y));
        }
    };
    // As large as the texture, every pixel of both triangles is the texture's.
    Start();
    SlopeTexture();
    strip(0x80808080, {{8, 4, 0, 0, 1}, {24, 4, 1, 0, 1}, {8, 20, 0, 1, 1}, {24, 20, 1, 1, 1}});
    bool isSame = true;
    for (int y = 0; y < 16; y++) {
        for (int x = 0; x < 16; x++) {
            isSame = isSame && PixelAt(8 + x, 4 + y) == (static_cast<std::uint32_t>(x * 16 | y * 16 << 8) | 0x80000000);
        }
    }
    CHECK(isSame && PixelAt(7, 4) == 0 && PixelAt(24, 4) == 0 && PixelAt(8, 20) == 0);

    // The colour multiplies it.
    strip(0x40408040, {{0, 0, 0, 0, 1}, {16, 0, 1, 0, 1}, {0, 16, 0, 1, 1}});
    CHECK(PixelAt(4, 2) == 0x40002020);

    // The right side is twice as far away. Halfway there, S / Q is 0.25 / 0.75, or 5.33 pixels.
    strip(0x80808080, {{0, 0, 0, 0, 1}, {16, 0, 1, 0, 0.5f}, {0, 16, 0, 1, 1}, {16, 16, 1, 1, 0.5f}});
    CHECK(PixelAt(8, 0) == 0x80000050 && PixelAt(0, 0) == 0x80000000);

    // Smoothed, 5.33 is 13 sixteenths of the way from 4 to 5: 64 + 13.
    WriteRegister(kTex1, 1 << 5 | 1 << 6);
    WriteRegister(kClamp, 1 | 1 << 2);
    strip(0x80808080, {{0, 0, 0, 0, 1}, {16, 0, 1, 0, 0.5f}, {0, 16, 0, 1, 1}, {16, 16, 1, 1, 0.5f}});
    CHECK(PixelAt(8, 0) == 0x8000004D);

    // Places in sixteenths of a pixel don't depend on Q.
    Start();
    SlopeTexture();
    WriteRegister(kPrim, 3 | 1 << 4 | 1 << 8);
    WriteRegister(kRgbaq, 0x80808080);
    WriteRegister(kUv, 16);
    WriteRegister(kXyz2, At(0, 0));
    WriteRegister(kUv, 9 * 16);
    WriteRegister(kXyz2, At(16, 0));
    WriteRegister(kUv, 16 | 8 * 16 << 16);
    WriteRegister(kXyz2, At(0, 16));
    CHECK(PixelAt(0, 0) == 0x80000010 && PixelAt(6, 4) == 0x80002040);

    // A corner that is infinitely far into the texture leaves the pixels out.
    Start();
    SlopeTexture();
    strip(0x80808080, {{0, 0, 0, 0, 0}, {16, 0, 1, 0, 0}, {0, 16, 0, 1, 0}});
    CHECK(PixelAt(3, 3) == 0);
}

// Copies a rectangle out of video memory (1) or inside it (2). The order is the corner to start in.
static void Copy(int direction, const Buffer& from, int fromX, int fromY, const Buffer& to, int toX, int toY, int width,
                 int height, int order = 0) {
    const auto place = [](const Buffer& buffer) {
        return static_cast<U64>(buffer.address | buffer.width << 16 | buffer.format << 24);
    };
    WriteRegister(kBitBltBuf, place(from) | place(to) << 32);
    WriteRegister(kTrxPos, static_cast<U64>(fromX | fromY << 16) | static_cast<U64>(toX | toY << 16) << 32 |
                               static_cast<U64>(order) << 59);
    WriteRegister(kTrxReg, static_cast<U64>(width) | static_cast<U64>(height) << 32);
    WriteRegister(kTrxDir, static_cast<U64>(direction));
}

static void TestCopyOut() {
    using Bytes = std::vector<int>;
    // Everything after the image stays as it was.
    const auto copy = [](const Buffer& from, int x, int y, int width, int height, std::size_t size) {
        Copy(1, from, x, y, {}, 0, 0, width, height);
        unsigned char bytes[64];
        std::fill(std::begin(bytes), std::end(bytes), static_cast<unsigned char>(0xEE));
        // It can be taken in parts.
        ReadImage(bytes, 5);
        ReadImage(bytes + 5, sizeof(bytes) - 5);
        CHECK(std::all_of(bytes + size, std::end(bytes), [](unsigned char byte) { return byte == 0xEE; }));
        return Bytes(bytes, bytes + size);
    };
    Start();
    Rectangle(0x44332211, 2, 1, 4, 3);
    Rectangle(0x88776655, 4, 1, 5, 2);
    CHECK(copy(kPicture, 3, 1, 2, 2, 16) ==
          Bytes({0x11, 0x22, 0x33, 0x44, 0x55, 0x66, 0x77, 0x88, 0x11, 0x22, 0x33, 0x44, 0, 0, 0, 0}));
    CHECK(copy({0, 1, kColour24}, 3, 1, 2, 2, 12) ==
          Bytes({0x11, 0x22, 0x33, 0x55, 0x66, 0x77, 0x11, 0x22, 0x33, 0, 0, 0}));
    CHECK(copy({0, 1, kIndexed8H}, 3, 1, 2, 2, 4) == Bytes({0x44, 0x88, 0x44, 0}));
    // The first of two pixels of 4 bits is in the lower half of a byte. An odd number of them leaves the last upper
    // half empty.
    Rectangle(0x21000000, 0, 0, 1, 1);
    Rectangle(0x43000000, 1, 0, 2, 1);
    Rectangle(0x65000000, 2, 0, 3, 1);
    CHECK(copy({0, 1, kIndexed4HL}, 0, 0, 3, 1, 2) == Bytes({0x31, 0x05}));
    CHECK(copy({0, 1, kIndexed4HH}, 0, 0, 3, 1, 2) == Bytes({0x42, 0x06}));

    // What a depth buffer has, which is what programs mostly read.
    Start(1 << 16 | 1 << 17);
    WriteRegister(kZbuf, 2 | static_cast<U64>(kDepth16S & 0xF) << 24);
    Rectangle(0, 0, 0, 1, 1, 0x1234);
    Rectangle(0, 1, 0, 3, 1, 0xABCD);
    CHECK(copy({64, 1, kDepth16S}, 0, 0, 4, 1, 8) == Bytes({0x34, 0x12, 0xCD, 0xAB, 0xCD, 0xAB, 0, 0}));

    // Copies come back in on the other side.
    const Buffer wide = {0, 32, kIndexed8};
    Write(wide, 2047, 0, 0x12);
    Write(wide, 0, 0, 0x34);
    CHECK(copy(wide, 2047, 0, 2, 1, 2) == Bytes({0x12, 0x34}));
    // Without a copy there's nothing to take, nor after another one has started.
    unsigned char byte = 0xEE;
    WriteRegister(kTrxDir, 3);
    ReadImage(&byte, 1);
    Copy(1, kPicture, 0, 0, {}, 0, 0, 1, 1);
    Copy(2, kPicture, 0, 0, kPicture, 1, 0, 1, 1);
    ReadImage(&byte, 1);
    CHECK(byte == 0xEE);
}

static void TestCopyInside() {
    Start();
    const auto draw = [] {
        Rectangle(1, 0, 0, 1, 1);
        Rectangle(2, 1, 0, 2, 1);
        Rectangle(3, 0, 1, 1, 2);
        Rectangle(4, 1, 1, 2, 2);
    };
    draw();
    Copy(2, kPicture, 0, 0, kPicture, 10, 20, 2, 2);
    CHECK(PixelAt(10, 20) == 1 && PixelAt(11, 20) == 2 && PixelAt(10, 21) == 3 && PixelAt(11, 21) == 4);
    CHECK(PixelAt(12, 20) == 0 && PixelAt(10, 22) == 0 && PixelAt(0, 0) == 1);
    // What is drawn next goes over the copy.
    Rectangle(5, 11, 20, 12, 21);
    CHECK(PixelAt(10, 20) == 1 && PixelAt(11, 20) == 5);

    // Places that overlap need the right corner to start in, so that no pixel is changed before it's copied: the lower
    // left one, the upper right one and the lower right one.
    Copy(2, kPicture, 0, 0, kPicture, 0, 1, 2, 2, 1);
    CHECK(PixelAt(0, 1) == 1 && PixelAt(1, 1) == 2 && PixelAt(0, 2) == 3 && PixelAt(1, 2) == 4);
    draw();
    Copy(2, kPicture, 0, 0, kPicture, 1, 0, 2, 2, 2);
    CHECK(PixelAt(1, 0) == 1 && PixelAt(2, 0) == 2 && PixelAt(1, 1) == 3 && PixelAt(2, 1) == 4);
    draw();
    Copy(2, kPicture, 0, 0, kPicture, 1, 1, 2, 2, 3);
    CHECK(PixelAt(1, 1) == 1 && PixelAt(2, 1) == 2 && PixelAt(1, 2) == 3 && PixelAt(2, 2) == 4);
    draw();
    Copy(2, kPicture, 1, 1, kPicture, 0, 0, 2, 2, 0);
    CHECK(PixelAt(0, 0) == 4 && PixelAt(1, 0) == 2 && PixelAt(0, 1) == 3 && PixelAt(1, 1) == 4);

    // The format can change if the pixels have the same number of bits: here from an opacity to an 8-bit texture.
    Start();
    Rectangle(0xAB000000, 0, 0, 1, 1);
    Copy(2, {0, 1, kIndexed8H}, 0, 0, {0x100, 2, kIndexed8}, 3, 0, 1, 1);
    CHECK(Read({0x100, 2, kIndexed8}, 3, 0) == 0xAB);
    Copy(2, kPicture, 0, 0, {0x100, 2, kIndexed8}, 4, 0, 1, 1);
    CHECK(Read({0x100, 2, kIndexed8}, 4, 0) == 0);
}

static void TestPalette() {
    Start();
    CopyTexture(kIndexed8, 8, 1, {0xFF281F1817100F08});
    WriteRegister(kTex0, Texture(kIndexed8, 1));
    Textured(0, 0, 8, 1, 0, Floats(0.5f, 1.0f / 16), 0);
    const std::uint32_t expected[] = {0x08, 0x0F, 0x10, 0x17, 0x18, 0x1F, 0x28, 0xFF};
    for (int i = 0; i < 8; i++) {
        CHECK(PixelAt(i, 0) == Colour(expected[i]));
    }
}

static void TestAlphaTest() {
    // Draws only what is at least half opaque.
    Start(1 | 5 << 1 | 0x40 << 4 | kNoTest);
    Rectangle(0x3F000001, 0, 0, 1, 1);
    Rectangle(0x40000002, 1, 0, 2, 1);
    CHECK(PixelAt(0, 0) == 0 && PixelAt(1, 0) == 0x40000002);
    // On failure, draws the colour but neither the opacity nor the depth.
    WriteRegister(kTest, 1 | 5 << 1 | 0x40 << 4 | 3 << 12 | kNoTest);
    Rectangle(0x3F000001, 1, 0, 2, 1, 9);
    CHECK(PixelAt(1, 0) == 0x40000001 && Read(kDepth, 1, 0) == 0);
}

// Packets, in a chain.

alignas(16) static U64 sMemory[512];

static U64 Tag(int id, int quadwords, const void* to = nullptr) {
    return static_cast<U64>(quadwords) | static_cast<U64>(id) << 28 | static_cast<U64>(to ? GetAddress(to) : 0) << 32;
}
static U64 Direct(int quadwords) {
    return 0x11000000 | static_cast<U64>(0x50000000 | quadwords) << 32;
}

static void TestAddresses() {
    alignas(16) static unsigned char other[64];
    CHECK(GetAddress(sMemory) == 0);
    CHECK(AddMemory(sMemory, sizeof(sMemory)) && AddMemory(other, sizeof(other)));
    const unsigned int address = GetAddress(sMemory);
    CHECK(address != 0 && address % 16 == 0 && AddMemory(sMemory, sizeof(sMemory)) && GetAddress(sMemory) == address);
    CHECK(GetAddress(&sMemory[3]) == address + 24 && GetPointer(address + 24) == &sMemory[3]);
    CHECK(GetPointer(address + 24 + 0x20000000) == &sMemory[3]);
    CHECK(GetPointer(GetAddress(other)) == other && GetPointer(address + sizeof(sMemory)) == nullptr);
    CHECK(!AddMemory(other + 1, 16) && !AddMemory(other, 0) && GetPointer(0) == nullptr);
}

static void TestChain() {
    CHECK(AddMemory(sMemory, sizeof(sMemory)));
    Start();
    // cnt: a packet that sets the shape and colour, whose registers are named one by one.
    U64* p = sMemory;
    *p++ = Tag(1, 3);
    *p++ = Direct(3);
    *p++ = 1 | 1ull << 60;
    *p++ = 0xE;
    *p++ = 6;
    *p++ = kPrim;
    *p++ = 0; // an empty packet
    *p++ = 0;
    // ref: corners from elsewhere, in the packed form, two at a time.
    U64* corners = &sMemory[100];
    *p++ = Tag(3, 4, corners);
    *p++ = Direct(4);
    corners[0] = 1 | 3ull << 60;
    corners[1] = 0x551;
    corners[2] = 0x22ull << 32 | 0x11;
    corners[3] = 0x80ull << 32 | 0x33;
    corners[4] = (0x7000ull + 1 * 16) | (0x7000ull + 2 * 16) << 32;
    corners[6] = (0x7000ull + 3 * 16) | (0x7000ull + 4 * 16) << 32;
    // next, to an end that has registers in 64 bits.
    U64* last = &sMemory[200];
    *p++ = Tag(2, 0, last);
    *p++ = 0;
    *p++ = 0xFFFFFFFFFFFFFFFF; // skipped
    last[0] = Tag(7, 3);
    last[1] = Direct(3);
    last[2] = 1 | 1ull << 58 | 3ull << 60;
    last[3] = 0x551;
    last[4] = 0xAB;
    last[5] = At(8, 8);
    last[6] = At(9, 9);
    CHECK(SendChain(kVif1, GetAddress(sMemory) | 0x20000000));
    CHECK(PixelAt(1, 2) == 0x80332211 && PixelAt(2, 3) == 0x80332211 && PixelAt(3, 3) == 0 && PixelAt(0, 2) == 0);
    CHECK(PixelAt(8, 8) == 0xAB && PixelAt(9, 8) == 0);
}

// The GIF gets no second half of the tags, and can be sent a packet by itself.
static void TestGif() {
    CHECK(AddMemory(sMemory, sizeof(sMemory)));
    Start();
    const U64 packet[] = {4 | 1ull << 60, 0xE, 6, kPrim, 0x99, kRgbaq, At(3, 3), kXyz2, At(4, 4), kXyz2};
    sMemory[0] = Tag(7, 5);
    sMemory[1] = 0x14000000; // would start a program of the vector unit
    std::memcpy(&sMemory[2], packet, sizeof(packet));
    CHECK(SendChain(kGif, GetAddress(sMemory)));
    CHECK(PixelAt(3, 3) == 0x99);
    Start();
    SendPacket(packet, 5);
    CHECK(PixelAt(3, 3) == 0x99 && PixelAt(4, 4) == 0);
}

static void TestImagePacket() {
    CHECK(AddMemory(sMemory, sizeof(sMemory)));
    Start();
    // 4 by 1 pixels, with the image in a part of its own.
    const U64 parts[] = {Tag(1, 6),      Direct(6), 4 | 1ull << 60,           0xE,       1ull << 48, kBitBltBuf,
                         2ull << 32,     kTrxPos,   4 | 1ull << 32,           kTrxReg,   0,          kTrxDir,
                         1 | 2ull << 58, 0,         Tag(3, 1, &sMemory[100]), Direct(1), Tag(7, 0),  0};
    std::memcpy(sMemory, parts, sizeof(parts));
    sMemory[100] = 0x0000000200000001;
    sMemory[101] = 0x0000000400000003;
    CHECK(SendChain(kVif1, GetAddress(sMemory)));
    CHECK(PixelAt(1, 0) == 0 && PixelAt(2, 0) == 1 && PixelAt(3, 0) == 2 && PixelAt(5, 0) == 4 && PixelAt(6, 0) == 0);
}

static void TestBroken() {
    CHECK(AddMemory(sMemory, sizeof(sMemory)));
    CHECK(!SendChain(kVif1, 0x10));
    sMemory[0] = Tag(2, 0, sMemory);
    CHECK(!SendChain(kVif1, GetAddress(sMemory))); // a loop
    sMemory[0] = Tag(7, 0xFFFF);
    CHECK(!SendChain(kVif1, GetAddress(sMemory))); // past the end of memory
    sMemory[0] = Tag(7, 0);
    sMemory[1] = 0x40000000; // there is no such code
    CHECK(!SendChain(kVif1, GetAddress(sMemory)));
    // The next one starts afresh.
    sMemory[1] = 0;
    CHECK(SendChain(kVif1, GetAddress(sMemory)));
    // call and ret
    sMemory[0] = Tag(5, 0, &sMemory[20]);
    sMemory[2] = Tag(7, 0);
    sMemory[20] = Tag(6, 0);
    CHECK(SendChain(kVif1, GetAddress(sMemory)));
}

// The size of what the window shows, and the colours at places in it.
static void CheckWindow(const std::vector<std::pair<SDL_Point, int>>& expected) {
    CHECK(UpdateWindow());
    const std::string path =
        (std::filesystem::temp_directory_path() / ("ps2host-" + std::to_string(SDL_GetTicksNS()) + ".png")).string();
    CHECK(SaveWindowImage(path.c_str()));
    SDL_Surface* surface = SDL_LoadPNG(path.c_str());
    std::filesystem::remove(path);
    CHECK(surface && surface->w == 960 && surface->h == 720);
    for (const auto& [place, colour] : expected) {
        Uint8 r, g, b;
        CHECK(SDL_ReadSurfacePixel(surface, place.x, place.y, &r, &g, &b, nullptr));
        CHECK((r << 16 | g << 8 | b) == colour);
    }
    SDL_DestroySurface(surface);
}

static void TestDisplay() {
    RunHeadless();
    CHECK(OpenWindow("Test"));
    Start();
    WriteRegister(kFrame, 1 | 1ull << 16); // 32 rows further
    Rectangle(0x0000FF, 0, 0, 32, 32);
    Rectangle(0x00FF00, 32, 32, 64, 64);
    // Nothing is chosen yet.
    ShowDisplay();
    CheckWindow({{{5, 5}, 0}, {{955, 715}, 0}});

    // The second circuit shows 64 by 64 pixels, each 4 units wide, from 32 rows into memory. A square picture fills the
    // window, which is 4 by 3.
    const U64 square = 3ull << 23 | 255ull << 32 | 63ull << 44;
    WriteDisplayRegister(kPmode, 2);
    WriteDisplayRegister(kDispFb2, 1 | 1 << 9);
    WriteDisplayRegister(kDisplay2, square);
    ShowDisplay();
    CheckWindow(
        {{{5, 5}, 0xFF0000}, {{460, 340}, 0xFF0000}, {{500, 380}, 0xFF00}, {{955, 715}, 0xFF00}, {{955, 5}, 0}});

    // From another place in the buffer, only the lower right quarter.
    WriteDisplayRegister(kDispFb2, 1 | 1 << 9 | 32ull << 32 | 32ull << 43);
    WriteDisplayRegister(kDisplay2, 3ull << 23 | 127ull << 32 | 31ull << 44);
    ShowDisplay();
    CheckWindow({{{5, 5}, 0xFF00}, {{955, 715}, 0xFF00}});

    // The first circuit has registers of its own. An interlaced signal that repeats its lines needs half as many.
    WriteDisplayRegister(kPmode, 1);
    WriteDisplayRegister(kDispFb1, 1 | 1 << 9);
    WriteDisplayRegister(kDisplay1, square);
    WriteDisplayRegister(kSmode2, 3);
    ShowDisplay();
    CheckWindow({{{5, 5}, 0xFF0000}, {{460, 700}, 0xFF0000}, {{500, 700}, 0}});
    WriteDisplayRegister(kSmode2, 1);
    ShowDisplay();
    CheckWindow({{{460, 340}, 0xFF0000}, {{500, 380}, 0xFF00}});

    // 16 bits a pixel.
    Start();
    WriteRegister(kFrame, 1ull << 16 | static_cast<U64>(kColour16S) << 24);
    Rectangle(Rgba(0xFF, 0x47, 0, 0), 0, 0, 64, 64);
    WriteDisplayRegister(kPmode, 2);
    WriteDisplayRegister(kDispFb2, 1 << 9 | static_cast<U64>(kColour16S) << 15);
    WriteDisplayRegister(kDisplay2, square);
    ShowDisplay();
    CheckWindow({{{5, 5}, 0xF84000}, {{955, 715}, 0xF84000}});

    ResetGraphics();
    ShowDisplay();
    CheckWindow({{{5, 5}, 0}});
    CloseWindow();
}

// The cases that draw. "all" and a resolution runs them on a graphics card.
static const TestCase drawing[] = {{"sprite", TestSprite},
                                   {"depth", TestDepth},
                                   {"short-depth", TestShortDepth},
                                   {"short-colour", TestShortColour},
                                   {"marks", TestMarks},
                                   {"alpha", TestAlphaTest},
                                   {"blend", TestBlend},
                                   {"triangle", TestTriangle},
                                   {"shading", TestShading},
                                   {"fog", TestFog},
                                   {"lines", TestLines},
                                   {"texture", TestTexture},
                                   {"texture-formats", TestTextureFormats},
                                   {"upper-bits", TestUpperBits},
                                   {"region", TestRegion},
                                   {"own-texture", TestOwnTexture},
                                   {"palette", TestPalette},
                                   {"smooth", TestSmooth},
                                   {"textured-triangle", TestTexturedTriangle},
                                   {"chain", TestChain},
                                   {"image", TestImagePacket},
                                   {"copy-out", TestCopyOut},
                                   {"copy-inside", TestCopyInside},
                                   {"gif", TestGif}};

int main(int argc, char** argv) {
    if (argc == 3 && std::strcmp(argv[1], "all") == 0) {
        SDL_GPUDevice* device = OpenTestDevice();
        const auto scale = static_cast<std::uint32_t>(std::atoi(argv[2])) * SCALE_ONE;
        SetRenderer(MakeGraphicsCardRenderer(device, {scale, scale}));
        CHECK(GetRenderer().GetScale().across == scale);
        for (const TestCase& test : drawing) {
            test.run();
        }
        SetRenderer(nullptr);
        SDL_DestroyGPUDevice(device);
        return 0;
    }
    for (const TestCase& test : drawing) {
        if (argc == 2 && std::strcmp(argv[1], test.name) == 0) {
            test.run();
            return 0;
        }
    }
    const TestCase cases[] = {{"memory", TestMemory},
                              {"formats", TestFormats},
                              {"addresses", TestAddresses},
                              {"broken", TestBroken},
                              {"display", TestDisplay}};
    return RunCase(cases, argc, argv);
}
