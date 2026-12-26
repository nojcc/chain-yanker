// Compares what a graphics card draws with what the processor draws, on shapes made up from random numbers.
#include <algorithm>
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <initializer_list>
#include <random>
#include <string>
#include <vector>

#include <SDL3/SDL.h>

#include "graphics/chip.h"
#include "graphics/graphics_card.h"
#include "graphics/memory.h"
#include "ps2host/graphics.h"
#include "ps2host/video.h"
#include "test.h"
#include "test_device.h"

using namespace Ps2Host;

using U64 = std::uint64_t;

static SDL_GPUDevice* device;

constexpr int kWidth = 256, kHeight = 128;
constexpr int kWidthUnits = kWidth / 64;
// The first pages of two pictures, a depth buffer, and the textures and palettes.
constexpr int kPicture = 0, kOther = 16, kDepthStart = 32, kTextures = 64, kPalettes = 128;
static const Buffer kPictureBuffer = {kPicture * 32, kWidthUnits, kColour32};

static void UseCard(std::uint32_t across, std::uint32_t down) {
    SetRenderer(MakeGraphicsCardRenderer(device, {across, down}));
    CHECK(GetRenderer().GetScale().across == across);
}

static void UseProcessor() {
    SetRenderer(nullptr);
}

static void Start(int frame = kPicture) {
    WriteRegister(kFrame, static_cast<U64>(frame) | static_cast<U64>(kWidthUnits) << 16);
    WriteRegister(kZbuf, kDepthStart | 0xAull << 24);
    WriteRegister(kScissor, static_cast<U64>(kWidth - 1) << 16 | static_cast<U64>(kHeight - 1) << 48);
    WriteRegister(kXyOffset, 0x7000 | 0x7000ull << 32);
    WriteRegister(kTest, 1 << 16 | 1 << 17);
    WriteRegister(kColClamp, 1);
    WriteRegister(kPabe, 0);
    WriteRegister(kTex1, 0);
    WriteRegister(kClamp, 0);
    WriteRegister(kFba, 0);
}

static U64 At(int x, int y, U64 z = 0) {
    return static_cast<U64>(0x7000 + x) | static_cast<U64>(0x7000 + y) << 16 | z << 32;
}

static U64 Floats(float a, float b) {
    std::uint32_t words[2];
    std::memcpy(&words[0], &a, 4);
    std::memcpy(&words[1], &b, 4);
    return words[0] | static_cast<U64>(words[1]) << 32;
}

// Fills a part of memory through the chip, with something that has edges as well as slopes.
static void Fill(std::mt19937& random, int page, int rows) {
    WriteRegister(kBitBltBuf, static_cast<U64>(page * 32) << 32 | static_cast<U64>(kWidthUnits) << 48);
    WriteRegister(kTrxPos, 0);
    WriteRegister(kTrxReg, static_cast<U64>(kWidth) | static_cast<U64>(rows) << 32);
    WriteRegister(kTrxDir, 0);
    const auto start = static_cast<std::uint32_t>(random());
    for (int y = 0; y < rows; y++) {
        for (int x = 0; x < kWidth; x += 2) {
            const auto value = [&](int column) {
                return start + static_cast<std::uint32_t>(column) * 0x01030201 +
                       static_cast<std::uint32_t>(y) * 0x02010305 + ((column ^ y) & 16 ? 0x40506070 : 0);
            };
            WriteRegister(kHwReg, value(x) | static_cast<U64>(value(x + 1)) << 32);
        }
    }
}

// Copies a part of what was drawn to another place, inside video memory or by way of the program's.
static void CopyPart(std::mt19937& random) {
    const auto pick = [&](int count) { return static_cast<U64>(random() % static_cast<unsigned int>(count)); };
    const int formats[][2] = {
        {kColour32, kDepth32}, {kColour16, kDepth16S}, {kColour24, kDepth24}, {kIndexed8H, kIndexed8}};
    const auto& pair = formats[pick(4)];
    const auto place = [&](U64 page) {
        return page * 32 | static_cast<U64>(kWidthUnits) << 16 | static_cast<U64>(pair[pick(2)]) << 24;
    };
    const U64 width = 8 + pick(8) * 8, height = 1 + pick(32);
    const U64 to = place(pick(3) * 16) << 32, size = width | height << 32;
    WriteRegister(kBitBltBuf, place(pick(3) * 16) | to);
    WriteRegister(kTrxPos, pick(128) | pick(64) << 16 | pick(128) << 32 | pick(64) << 48 | pick(4) << 59);
    WriteRegister(kTrxReg, size);
    const bool isInside = pick(2) == 0;
    WriteRegister(kTrxDir, isInside ? 2 : 1);
    if (!isInside) {
        std::vector<U64> data(static_cast<std::size_t>(width * height) * 4 / sizeof(U64));
        ReadImage(data.data(), data.size() * sizeof(U64));
        WriteRegister(kTrxDir, 0);
        for (const U64 each : data) {
            WriteRegister(kHwReg, each);
        }
    }
}

// Shapes of every kind, with every setting that the chip's other registers have. Pictures can be read as textures too,
// and in other formats than they were drawn in.
static void DrawScene(std::mt19937& random, int shapes, bool readsPictures) {
    const auto pick = [&](int count) { return static_cast<int>(random() % static_cast<unsigned int>(count)); };
    const auto choose = [&](std::initializer_list<int> values) {
        return values.begin()[pick(static_cast<int>(values.size()))];
    };
    for (int i = 0; i < shapes; i++) {
        if (i % 50 == 25) {
            Fill(random, kTextures + pick(2) * 16, 32);
        }
        if (i % 25 == 10) {
            CopyPart(random);
        }
        const bool usesOther = pick(4) == 0;
        const int frame = usesOther ? kOther : kPicture;
        Start(frame);
        const int format = choose({kColour32, kColour32, kColour32, kColour32, kColour24, kColour16, kColour16S});
        const int depthFormat = choose({kDepth16S, kDepth16S, kDepth16S, kDepth16, kDepth24, kDepth32});
        WriteRegister(kZbuf, static_cast<U64>(kDepthStart) | static_cast<U64>(depthFormat & 0xF) << 24 |
                                 static_cast<U64>(pick(3) == 0) << 32);
        const U64 depthTest = static_cast<U64>(1 + pick(3)) << 17;
        const U64 opacityTest = pick(3) == 0 ? 1 | static_cast<U64>(pick(8)) << 1 | static_cast<U64>(pick(256)) << 4 |
                                                   static_cast<U64>(pick(4)) << 12
                                             : 0;
        const U64 markTest = pick(6) == 0 ? static_cast<U64>(1 | pick(2) << 1) << 14 : 0;
        WriteRegister(kTest, 1 << 16 | depthTest | opacityTest | markTest);
        if (pick(4) == 0) {
            const int left = pick(kWidth - 32), top = pick(kHeight - 32);
            WriteRegister(kScissor, static_cast<U64>(left) | static_cast<U64>(left + 31) << 16 |
                                        static_cast<U64>(top) << 32 | static_cast<U64>(top + 31) << 48);
        }
        WriteRegister(kFrame, static_cast<U64>(frame) | static_cast<U64>(kWidthUnits) << 16 |
                                  static_cast<U64>(format) << 24 |
                                  (pick(5) == 0 ? static_cast<U64>(random()) << 32 : 0));
        WriteRegister(kFba, static_cast<U64>(pick(6) == 0));
        WriteRegister(kAlpha, static_cast<U64>(pick(3) | pick(3) << 2 | pick(3) << 4 | pick(3) << 6) |
                                  static_cast<U64>(pick(256)) << 32);
        WriteRegister(kColClamp, static_cast<U64>(pick(4) != 0));
        WriteRegister(kPabe, static_cast<U64>(pick(6) == 0));
        WriteRegister(kTex1, static_cast<U64>(pick(2) << 5 | pick(2) << 6 | pick(2)) | static_cast<U64>(pick(64))
                                                                                           << 32);
        WriteRegister(kTexa, static_cast<U64>(pick(256) | pick(2) << 15) | static_cast<U64>(pick(256)) << 32);
        // Repeating or not, for the whole texture or a part of it. The numbers of a part are any.
        U64 clamp = static_cast<U64>(pick(4) == 0 ? pick(4) : pick(2)) |
                    static_cast<U64>(pick(4) == 0 ? pick(4) : pick(2)) << 2;
        for (const int first : {4, 14, 24, 34}) {
            clamp |= static_cast<U64>(pick(128)) << first;
        }
        WriteRegister(kClamp, clamp);
        WriteRegister(kFogCol, random());

        const int kind = choose({6, 6, 6, 3, 3, 3, 1, 0}); // sprites, triangles, lines and points
        const bool isTextured = pick(3) != 0, usesPixels = pick(2) == 0;
        if (isTextured) {
            const int textureFormat = pick(2) == 0 ? choose({kColour32, kIndexed8, kIndexed4})
                                                   : choose({kColour24, kColour16, kColour16S, kIndexed8H, kIndexed4HL,
                                                             kIndexed4HH, kDepth32, kDepth24, kDepth16, kDepth16S});
            const int bits = PixelBits(textureFormat);
            const bool readsPicture = readsPictures && pick(2) == 0;
            // The size of 32 rows of memory, so that shapes read all of what changes.
            const int widthLog = readsPicture                                  ? 8
                                 : bits <= 8 && FirstBitOf(textureFormat) == 0 ? 7
                                 : bits == 16                                  ? 6
                                                                               : 5;
            const int heightLog = readsPicture ? 7 : widthLog;
            const int start = readsPicture ? choose({kPicture, kOther, kDepthStart}) : kTextures + pick(2) * 16;
            WriteRegister(kTex0, static_cast<U64>(start * 32) | static_cast<U64>(kWidthUnits) << 14 |
                                     static_cast<U64>(textureFormat) << 20 | static_cast<U64>(widthLog) << 26 |
                                     static_cast<U64>(heightLog) << 30 | static_cast<U64>(pick(2)) << 34 |
                                     static_cast<U64>(pick(2)) << 35 | static_cast<U64>(kPalettes * 32) << 37 |
                                     static_cast<U64>(bits == 4 ? pick(16) : 0) << 56 | 1ull << 61);
        }
        const int others = pick(2) << 3 | (pick(3) == 0) << 5 | pick(2) << 6; // shading, fog and blending
        WriteRegister(kPrim, static_cast<U64>(kind | (isTextured ? 1 << 4 : 0) | others | (usesPixels ? 1 << 8 : 0)));
        const int middleX = pick(kWidth * 16), middleY = pick(kHeight * 16), reach = 64 << pick(6);
        for (int corner = 0; corner < (kind == 3 ? 3 : kind == 0 ? 1 : 2); corner++) {
            const float q = pick(2) == 0 ? 1.0f : 0.25f + static_cast<float>(pick(64)) / 32;
            WriteRegister(kRgbaq, random() | Floats(0, q));
            WriteRegister(
                kSt, Floats(static_cast<float>(pick(512) - 128) / 256 * q, static_cast<float>(pick(512)) / 300 * q));
            WriteRegister(kUv, static_cast<U64>(pick(2048)) | static_cast<U64>(pick(2048)) << 16);
            WriteRegister(kFog, static_cast<U64>(random()) << 32);
            WriteRegister(kXyz2, At(middleX + pick(reach * 2) - reach, middleY + pick(reach * 2) - reach,
                                    static_cast<U64>(pick(4) == 0 ? pick(0x20000) : pick(0x4000))));
        }
    }
}

static std::vector<std::uint8_t> Draw(unsigned int seed, int shapes, bool readsPictures) {
    std::mt19937 random(seed);
    ResetGraphics();
    Start();
    for (const int page : {kPicture, kOther, kDepthStart, kTextures, kTextures + 16, kPalettes}) {
        Fill(random, page, page == kPalettes ? 32 : kHeight);
    }
    DrawScene(random, shapes, readsPictures);
    FinishDrawing();
    return {videoMemory, videoMemory + kMemorySize};
}

static int CountDifferences(const std::vector<std::uint8_t>& a, const std::vector<std::uint8_t>& b) {
    int count = 0;
    for (std::size_t i = 0; i < a.size(); i += 4) {
        count += std::memcmp(&a[i], &b[i], 4) != 0;
    }
    return count;
}

// In a whole number of times the resolution, one of every so many pixels is the console's.
static void TestSame(int resolution) {
    for (unsigned int seed = 1; seed <= 12; seed++) {
        // What was drawn has more pixels as a texture too, which only gives the same in the console's resolution.
        const bool readsPictures = resolution == 1;
        UseProcessor();
        const auto expected = Draw(seed, 400, readsPictures);
        UseCard(static_cast<std::uint32_t>(resolution) * SCALE_ONE, static_cast<std::uint32_t>(resolution) * SCALE_ONE);
        const int differences = CountDifferences(Draw(seed, 400, readsPictures), expected);
        if (differences != 0) {
            std::printf("seed %u: %d differ\n", seed, differences);
        }
        CHECK(differences == 0);
    }
}

static std::uint32_t PixelAt(int x, int y, int page = kPicture) {
    FinishDrawing();
    return ReadPixel({page * 32, kWidthUnits, kColour32}, x, y);
}

static void Rectangle(std::uint32_t colour, int left, int top, int right, int bottom) {
    WriteRegister(kPrim, 6);
    WriteRegister(kRgbaq, colour);
    WriteRegister(kXyz2, At(left * 16, top * 16));
    WriteRegister(kXyz2, At(right * 16, bottom * 16));
}

// A wider picture has more pixels across for the same places. Everything still covers all of what it covered.
static void TestWide() {
    for (const std::uint32_t across : {16u, 21u, 64u, 84u}) {
        UseCard(across, across > 32 ? 48 : 12);
        ResetGraphics();
        Start();
        Rectangle(1, 0, 0, kWidth, kHeight);
        Rectangle(2, 10, 5, 100, 50);
        Rectangle(3, 100, 5, 200, 50);
        bool isRight = true;
        for (int y = 0; y < kHeight; y++) {
            for (int x = 0; x < kWidth; x++) {
                const std::uint32_t expected = y < 5 || y >= 50 || x < 10 || x >= 200 ? 1 : x < 100 ? 2 : 3;
                isRight = isRight && PixelAt(x, y) == expected;
            }
        }
        CHECK(isRight);
    }
}

// TEX0 for a picture as it is.
static U64 Texture(int page, int format = kColour32) {
    return static_cast<U64>(page * 32) | static_cast<U64>(kWidthUnits) << 14 | static_cast<U64>(format) << 20 |
           8ull << 26 | 7ull << 30 | 1ull << 34 | 1ull << 35 | static_cast<U64>(kPalettes * 32) << 37 | 1ull << 61;
}

// Draws a rectangle that is as large as the picture, whose places in the texture start here, in sixteenths of a pixel.
static void Cover(int shape, int across, int down) {
    WriteRegister(kPrim, static_cast<U64>(shape | 1 << 4 | 1 << 8));
    WriteRegister(kRgbaq, 0x80808080);
    for (int corner = shape == 6 ? 0 : 1; corner < (shape == 6 ? 2 : 5); corner++) {
        const int right = shape == 6 ? corner : (corner - 1) % 2, bottom = shape == 6 ? corner : (corner - 1) / 2;
        WriteRegister(kUv, static_cast<U64>(across + right * kWidth * 16) |
                               static_cast<U64>(down + bottom * kHeight * 16) << 16);
        WriteRegister(kXyz2, At(right * kWidth * 16, bottom * kHeight * 16));
    }
}

static void CopyPicture(int from, int to, int part) {
    Start(to);
    WriteRegister(kZbuf, 1ull << 32);
    WriteRegister(kTex0, Texture(from));
    Cover(6, part, part);
}

static std::vector<std::uint32_t> ReadAll(int page) {
    FinishDrawing();
    std::vector<std::uint32_t> pixels;
    for (int y = 0; y < kHeight - 1; y++) {
        for (int x = 0; x < kWidth - 1; x++) {
            pixels.push_back(ReadPixel({page * 32, kWidthUnits, kColour32}, x, y));
        }
    }
    return pixels;
}

// The console's pixels only show some of the card's. Triangles that start a part of a pixel later show others.
static std::vector<std::uint32_t> Reveal(int page, int across, int down) {
    Start(48);
    WriteRegister(kZbuf, 1ull << 32);
    WriteRegister(kTex0, Texture(page));
    Cover(4, 8 + across * 4, 8 + down * 4);
    return ReadAll(48);
}

// Lines that are thinner than the console's pixels.
static void DrawLines(int page) {
    Start(page);
    for (int i = 0; i < 40; i++) {
        WriteRegister(kPrim, 3);
        WriteRegister(kRgbaq, 0x80000000u + static_cast<std::uint32_t>(i) * 0x03000005 + 1);
        WriteRegister(kXyz2, At(i * 90, 0));
        WriteRegister(kXyz2, At(i * 90 + 9, 0));
        WriteRegister(kXyz2, At(i * 90 + 200, kHeight * 16));
    }
}

// A copy of a whole picture has all of its pixels, wherever in a pixel the copy starts.
static void TestCopy() {
    for (const std::uint32_t across : {24u, 48u, 64u}) {
        UseCard(across, 48);
        for (const int part : {0, 8, 15}) {
            ResetGraphics();
            DrawLines(kOther);
            CopyPicture(kOther, kPicture, part);
            const auto first = Reveal(kOther, 0, 0);
            CHECK(across != 48 || first != Reveal(kOther, 1, 0));
            for (int i = 0; i < 16; i++) {
                CHECK(Reveal(kPicture, i % 4, i / 4) == Reveal(kOther, i % 4, i / 4));
            }
            CHECK(Reveal(kPicture, 0, 0) == first);
        }
    }
}

// A drawn picture has all of its pixels as well when its opacity is the numbers of a palette.
static void TestOpacity() {
    UseCard(48, 48);
    ResetGraphics();
    Start();
    std::mt19937 random(7);
    Fill(random, kPalettes, 32);
    DrawLines(kOther);
    const auto colourOf = [](std::uint32_t number) {
        const int n = static_cast<int>(number);
        return ReadPixel({kPalettes * 32, 1, kColour32}, (n & 7) | (n >> 1 & 8), (n >> 3 & 1) | (n >> 4 & 0xE));
    };
    for (const int format : {kIndexed8H, kIndexed4HL, kIndexed4HH}) {
        Start();
        WriteRegister(kZbuf, 1ull << 32);
        WriteRegister(kTex0, Texture(kOther, format));
        Cover(6, 0, 0);
        for (int i = 0; i < 16; i++) {
            const auto drawn = Reveal(kOther, i % 4, i / 4), result = Reveal(kPicture, i % 4, i / 4);
            bool isRight = true;
            for (std::size_t j = 0; j < drawn.size(); j++) {
                const std::uint32_t opacity = drawn[j] >> 24;
                const std::uint32_t number = format == kIndexed8H    ? opacity
                                             : format == kIndexed4HL ? opacity & 0xF
                                                                     : opacity >> 4;
                isRight = isRight && result[j] == colourOf(number);
            }
            CHECK(isRight);
        }
    }
}

// Something that was drawn can be a texture in another format. The card's extra pixels are lost, but it's what the
// processor gets.
static void TestOtherFormats() {
    std::vector<std::vector<std::uint32_t>> results;
    for (const std::uint32_t scale : {0u, 12u, 24u, 48u}) {
        if (scale == 0) {
            UseProcessor();
        } else {
            UseCard(scale, scale);
        }
        std::mt19937 random(5);
        ResetGraphics();
        Start();
        Fill(random, kPalettes, 32);
        DrawLines(kOther);
        for (const int format : {kIndexed8, kIndexed4}) {
            Start();
            WriteRegister(kTex0, Texture(kOther, format));
            Cover(6, 0, 0);
            const auto pixels = ReadAll(kPicture);
            results.push_back(pixels);
            CHECK(pixels == results[format == kIndexed8 ? 0 : 1]);
        }
        // A picture that is its own texture is read before it changes.
        Start(kOther);
        WriteRegister(kTex0, Texture(kOther));
        const std::uint32_t before = PixelAt(9, 9, kOther);
        Cover(6, 0, 0);
        CHECK(PixelAt(9, 9, kOther) == before);
    }
}

// Memory can be written by the processor and the card in turns.
static void TestMemory() {
    UseCard(48, 48);
    ResetGraphics();
    Start();
    Rectangle(1, 0, 0, 64, 64);
    // An image over a part of it.
    WriteRegister(kBitBltBuf, static_cast<U64>(kWidthUnits) << 48);
    WriteRegister(kTrxPos, 8ull << 32 | 8ull << 48);
    WriteRegister(kTrxReg, 8 | 1ull << 32);
    WriteRegister(kTrxDir, 0);
    for (int i = 0; i < 4; i++) {
        WriteRegister(kHwReg, 0x0000000700000007);
    }
    CHECK(PixelAt(7, 8) == 1 && PixelAt(8, 8) == 7 && PixelAt(15, 8) == 7 && PixelAt(16, 8) == 1 && PixelAt(8, 9) == 1);
    Rectangle(2, 10, 8, 12, 9);
    CHECK(PixelAt(8, 8) == 7 && PixelAt(10, 8) == 2 && PixelAt(12, 8) == 7 && PixelAt(63, 63) == 1);

    // Two buffers that share pages: the second starts 32 rows into the first.
    Start(kWidthUnits);
    Rectangle(3, 0, 0, 16, 16);
    CHECK(PixelAt(0, 31) == 1 && PixelAt(0, 32) == 3 && PixelAt(15, 47) == 3 && PixelAt(16, 32) == 1);
    Start();
    Rectangle(4, 0, 40, 4, 41);
    CHECK(PixelAt(0, 40) == 4 && PixelAt(4, 40) == 3 && PixelAt(0, 41) == 3);

    // Rows that are further down than any before.
    WriteRegister(kScissor, static_cast<U64>(kWidth - 1) << 16 | 2047ull << 48);
    Rectangle(5, 0, 700, 8, 701);
    CHECK(PixelAt(0, 700) == 5 && PixelAt(8, 700) == 0 && PixelAt(0, 40) == 4 && PixelAt(63, 63) == 1);

    // What the card drew stays when the processor takes over, and is gone after a reset.
    UseProcessor();
    CHECK(ReadPixel(kPictureBuffer, 0, 700) == 5);
    UseCard(12, 12);
    CHECK(PixelAt(0, 700) == 5);
    Rectangle(6, 1, 1, 2, 2);
    ResetGraphics();
    CHECK(PixelAt(1, 1) == 0 && PixelAt(0, 700) == 0);
}

// More shapes and textures than there is room for at a time.
static void TestMany() {
    UseCard(12, 12);
    ResetGraphics();
    Start();
    WriteRegister(kAlpha, 0x8000000029);
    for (int i = 0; i < 40000; i++) {
        WriteRegister(kPrim, 6 | 1 << 6);
        WriteRegister(kRgbaq, 1);
        WriteRegister(kXyz2, At(i % 200 * 16, 0));
        WriteRegister(kXyz2, At(i % 200 * 16 + 16, 16));
    }
    CHECK(PixelAt(0, 0) == 200 && PixelAt(199, 0) == 200 && PixelAt(200, 0) == 0);

    std::mt19937 random(3);
    Fill(random, kTextures, kHeight);
    for (std::uint32_t i = 0; i < 600; i++) {
        Start();
        WriteRegister(kZbuf, 1ull << 32);
        // A new texture of 32 thousand pixels, of which the first one shows.
        WriteRegister(kBitBltBuf, static_cast<U64>(kTextures * 32) << 32 | static_cast<U64>(kWidthUnits) << 48);
        WriteRegister(kTrxPos, 0);
        WriteRegister(kTrxReg, 2 | 1ull << 32);
        WriteRegister(kTrxDir, 0);
        WriteRegister(kHwReg, i);
        WriteRegister(kTex0, Texture(kTextures));
        const int left = static_cast<int>(i % 200);
        WriteRegister(kScissor, static_cast<U64>(left) | static_cast<U64>(left) << 16 | 2ull << 32 | 2ull << 48);
        WriteRegister(kPrim, 6 | 1 << 4 | 1 << 8);
        WriteRegister(kUv, 0);
        WriteRegister(kXyz2, At(left * 16, 2 * 16));
        WriteRegister(kUv, static_cast<U64>(kWidth * 16) | static_cast<U64>(kHeight * 16) << 16);
        WriteRegister(kXyz2, At((left + kWidth) * 16, (2 + kHeight) * 16));
    }
    CHECK(PixelAt(0, 2) == 400 && PixelAt(199, 2) == 599);
}

// In a window, the picture goes from the card straight to the screen, in all of its pixels.
// Whether the window changes pictures only between two of the display's.
static bool WaitsForDisplay() {
    SDL_Window** windows = SDL_GetWindows(nullptr);
    CHECK(windows && windows[0]);
    int interval = 0;
    CHECK(SDL_GetRenderVSync(SDL_GetRenderer(windows[0]), &interval));
    SDL_free(windows);
    return interval == 1;
}

static void TestWindow() {
    SDL_DestroyGPUDevice(device);
    CHECK(SetVideo({true, 2, 16, 9}));
    CHECK(OpenWindow("Test"));
    CHECK(WaitsForDisplay());
    CHECK(GetRenderer().GetScale().across == 32 && GetRenderer().GetScale().down == 24);
    for (int frame = 0; frame < 5; frame++) {
        ResetGraphics();
        Start();
        Rectangle(0xFF, 0, 0, kWidth / 2, kHeight);
        Rectangle(frame % 2 == 0 ? 0xFF00 : 0xFF0000, kWidth / 2, 0, kWidth, kHeight / 2);
        WriteDisplayRegister(kPmode, 2);
        WriteDisplayRegister(kDispFb2, kWidthUnits << 9);
        WriteDisplayRegister(kDisplay2, static_cast<U64>(kWidth - 1) << 32 | static_cast<U64>(kHeight - 1) << 44);
        ShowDisplay();
        CHECK(UpdateWindow());
    }
    const std::string path =
        (std::filesystem::temp_directory_path() / ("ps2host-" + std::to_string(SDL_GetTicksNS()) + ".png")).string();
    CHECK(SaveWindowImage(path.c_str()));
    SDL_Surface* surface = SDL_LoadPNG(path.c_str());
    std::filesystem::remove(path);
    CHECK(surface);
    // The system makes the window smaller if the screen is, and then there are bars around the picture.
    const int width = std::min(surface->w, surface->h * 16 / 9), height = std::min(surface->h, surface->w * 9 / 16);
    const auto at = [&](int x, int y) {
        Uint8 r, g, b;
        CHECK(SDL_ReadSurfacePixel(surface, (surface->w - width) / 2 + width * x / 100,
                                   (surface->h - height) / 2 + height * y / 100, &r, &g, &b, nullptr));
        return r << 16 | g << 8 | b;
    };
    CHECK(at(2, 2) == 0xFF0000 && at(48, 98) == 0xFF0000 && at(52, 2) == 0x00FF00 && at(98, 48) == 0x00FF00);
    CHECK(at(52, 52) == 0 && at(98, 98) == 0);
    SDL_DestroySurface(surface);
    CloseWindow();

    // The same when the processor draws.
    CHECK(SetVideo({false, 1, 4, 3}));
    CHECK(OpenWindow("Test"));
    CHECK(WaitsForDisplay());
    CloseWindow();
}

int main(int argc, char** argv) {
    device = OpenTestDevice(kShaderFormat);
    if (argc == 3 && std::strcmp(argv[1], "same") == 0) {
        TestSame(std::atoi(argv[2]));
    } else {
        const TestCase cases[] = {
            {"wide", TestWide},     {"copy", TestCopy}, {"opacity", TestOpacity}, {"other-formats", TestOtherFormats},
            {"memory", TestMemory}, {"many", TestMany}, {"window", TestWindow}};
        const int result = RunCase(cases, argc, argv);
        if (result != 0) {
            return result;
        }
    }
    if (SDL_WasInit(SDL_INIT_VIDEO) != 0) { // the window's test has closed everything
        SetRenderer(nullptr);
        SDL_DestroyGPUDevice(device);
    }
    return 0;
}
