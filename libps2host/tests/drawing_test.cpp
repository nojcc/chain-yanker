// Draws shapes and compares the pixels with values worked out by hand. With "card" after the case's name, a graphics
// card draws, whose colours can be one level off. The last cases compare the two on shapes made up from random numbers.
#include "ps2host/drawing.h"

#include <algorithm>
#include <cmath>
#include <filesystem>
#include <iterator>
#include <limits>
#include <random>
#include <string>
#include <vector>

#include <SDL3/SDL.h>

#include "drawing/graphics_card.h"
#include "ps2host/video.h"
#include "test.h"
#include "test_device.h"

using namespace Ps2Host;
using Rendering::Size;
using Rendering::uint;
using Rendering::View;

static SDL_GPUDevice* device; // null if the processor draws

static void Use(const View& view) {
    Rendering::SetRenderer(device ? Rendering::MakeGraphicsCardRenderer(device, view)
                                  : Rendering::MakeProcessorRenderer(view));
    CHECK(Rendering::GetRenderer().view.resolution == view.resolution);
}

static int Difference(uint a, uint b) {
    int most = 0;
    for (int shift = 0; shift < 24; shift += 8) {
        most = std::max(most, std::abs(static_cast<int>(a >> shift & 0xFF) - static_cast<int>(b >> shift & 0xFF)));
    }
    return most;
}

struct Picture {
    Size size;
    std::vector<uint> colours;

    uint At(int x, int y) const {
        return colours[static_cast<std::size_t>(y * size.width + x)];
    }
    // Colours are written like numbers in the tests: blue, green and red.
    bool Is(int x, int y, uint colour) const {
        const bool isSame = Difference(At(x, y), colour) <= (device ? 1 : 0);
        if (!isSame) {
            std::fprintf(stderr, "(%d, %d) is %06X instead of %06X\n", x, y, At(x, y) & 0xFFFFFF, colour);
        }
        return isSame && At(x, y) >> 24 == 0xFF;
    }
    // Whether a rectangle has one colour and everything outside of it another one.
    bool HasOnly(int left, int top, int right, int bottom, uint colour, uint outside) const {
        for (int y = 0; y < size.height; y++) {
            for (int x = 0; x < size.width; x++) {
                if (!Is(x, y, x >= left && x < right && y >= top && y < bottom ? colour : outside)) {
                    return false;
                }
            }
        }
        return true;
    }
};

// Finishes a picture that has this many places.
static Picture Take(int width, int height) {
    ShowPicture();
    Picture picture = {Rendering::FindSize(Rendering::GetRenderer().view, width, height), {}};
    picture.colours.resize(static_cast<std::size_t>(picture.size.width) *
                           static_cast<std::size_t>(picture.size.height));
    CHECK(Rendering::GetRenderer().Read(picture.colours.data()));
    return picture;
}

static void Rectangle(float left, float top, float right, float bottom, uint colour, const Style& style = {},
                      float depth = 0) {
    const Corner corners[] = {{left, top, depth, 0, 0, colour},
                              {right, top, depth, 1, 0, colour},
                              {left, bottom, depth, 0, 1, colour},
                              {right, bottom, depth, 1, 1, colour}};
    DrawShape(corners, 4, style);
}

static Style With(Blend blend) {
    Style style;
    style.blend = blend;
    return style;
}

// A pixel is drawn if its top left corner is inside, or on the left or the top edge.
static void TestRectangles() {
    constexpr uint kBack = 0x302010, kFront = 0xC08040;
    Use({1, 4, 3});
    const struct {
        float left, top, right, bottom;
        int columns[2], rows[2];
    } cases[] = {
        {2, 1, 5, 3, {2, 5}, {1, 3}},
        {7.5f, 4, 9.5f, 5, {8, 10}, {4, 5}},
        {3, 2.25f, 4, 3.75f, {3, 4}, {3, 4}},
        {3.25f, 2, 3.75f, 4, {0, 0}, {0, 0}},
        {-3, -3, 1, 1, {0, 1}, {0, 1}},
        {15, 7, 40, 40, {15, 16}, {7, 8}},
        {-900, -900, 900, 900, {0, 16}, {0, 8}},
        {5, 3, 2, 1, {2, 5}, {1, 3}}, // from right to left
    };
    for (const auto& test : cases) {
        StartPicture(16, 8, kBack);
        Rectangle(test.left, test.top, test.right, test.bottom, kFront);
        CHECK(Take(16, 8).HasOnly(test.columns[0], test.rows[0], test.columns[1], test.rows[1], kFront, kBack));
    }

    // Nothing to draw, or nothing that makes sense.
    StartPicture(16, 8, kBack);
    Rectangle(2, 2, 2, 5, kFront);
    const float infinite = std::numeric_limits<float>::infinity();
    if (!device) {
        Rectangle(0, 0, infinite, 8, kFront);
        Rectangle(0, 0, std::nanf(""), 8, kFront);
    }
    const Corner two[] = {{0, 0, 0, 0, 0, kFront}, {16, 8, 0, 0, 0, kFront}};
    DrawShape(two, 2, {});
    CHECK(Take(16, 8).HasOnly(0, 0, 0, 0, 0, kBack));

    // A picture starts again with nothing in it, and what is drawn before one is left out.
    Rectangle(0, 0, 16, 8, kFront);
    StartPicture(8, 4, 0x010203);
    CHECK(Take(8, 4).HasOnly(0, 0, 0, 0, 0, 0x010203));
}

// Every pixel belongs to only one of two triangles that share an edge, and colours change evenly.
static void TestTriangles() {
    Use({1, 4, 3});
    StartPicture(64, 32, 0);
    // A fan around a point that isn't on a pixel, which covers everything. Each triangle adds 40 to the blue.
    constexpr uint kShare = 40 << 16;
    const float middle[] = {31.3f, 14.7f};
    const float around[][2] = {{-1, -1}, {20.5f, -5}, {65, -1}, {70, 13.1f},
                               {65, 33}, {33.3f, 40}, {-1, 33}, {-9, 11.9f}};
    for (std::size_t i = 0; i < std::size(around); i++) {
        const float *first = around[i], *second = around[(i + 1) % std::size(around)];
        const Corner corners[] = {{middle[0], middle[1], 0, 0, 0, 0x80000000 | kShare},
                                  {first[0], first[1], 0, 0, 0, 0x80000000 | kShare},
                                  {second[0], second[1], 0, 0, 0, 0x80000000 | kShare}};
        DrawShape(corners, 3, With(Blend::kAdd));
    }
    CHECK(Take(64, 32).HasOnly(0, 0, 64, 32, kShare, 0));

    // The red goes from 0 to 160 in 16 columns, and the green from 0 to 80 in 8 rows.
    StartPicture(16, 8, 0);
    const Corner corners[] = {{0, 0, 0, 0, 0, 0x80000000},
                              {16, 0, 0, 0, 0, 0x800000A0},
                              {0, 8, 0, 0, 0, 0x80005000},
                              {16, 8, 0, 0, 0, 0x800050A0}};
    DrawShape(corners, 4, {});
    const Picture picture = Take(16, 8);
    for (int y = 0; y < 8; y++) {
        for (int x = 0; x < 16; x++) {
            CHECK(picture.Is(x, y, static_cast<uint>(x * 10 | (y * 10) << 8)));
        }
    }
}

static void TestBlend() {
    constexpr uint kBack = 0xC89664, kFront = 0x0032C8; // 100, 150, 200 and 200, 50, 0
    Use({1, 4, 3});
    const struct {
        Blend blend;
        uint opacity, result;
    } cases[] = {
        {Blend::kReplace, 0x00, 0x0032C8},   {Blend::kReplace, 0xFF, 0x0032C8},
        {Blend::kMix, 0x00, kBack},          {Blend::kMix, 0x40, 0x646496}, // half of each: 150, 100, 100
        {Blend::kMix, 0x80, 0x0032C8},       {Blend::kMix, 0xA0, 0x0019E1}, // 1.25 times, less a quarter: 225, 25, -50
        {Blend::kMix, 0xC0, 0x0000FA},                                      // 1.5 times, less half: 250, 0, -100
        {Blend::kAdd, 0x40, 0xC8AFC8},                                      // 200, 175, 200
        {Blend::kAdd, 0x80, 0xC8C8FF},                                      // 300, 200, 200
        {Blend::kTakeAway, 0x20, 0xC88A32},                                 // 50, 137.5, 200
        {Blend::kTakeAway, 0x80, 0xC86400},                                 // -100, 100, 200
        {Blend::kTakeAway, 0xC0, 0xC84B00},                                 // -200, 75, 200
        {Blend::kBrighten, 0x00, kBack},                                    // the shape's own colour doesn't matter
        {Blend::kBrighten, 0x40, 0xFFE196},                                 // 150, 225, 300
        {Blend::kBrighten, 0x80, 0xFFFFC8},                                 // 200, 300, 400
        {Blend::kBrighten, 0xA0, 0xFFFFE1},                                 // 225, 337.5, 450
        {Blend::kContrast, 0x00, kBack},                                    // it differs by -100, 100 and 200
        {Blend::kContrast, 0x40, 0xFFC832},                                 // 50, 200, 300
        {Blend::kContrast, 0x80, 0xFFFA00},                                 // 0, 250, 400
        {Blend::kContrast, 0xC0, 0xFFFF00},                                 // -50, 300, 500
        {Blend::kAddBehind, 0x00, 0x0032C8},                                // the shape's own colour
        {Blend::kAddBehind, 0x40, 0x647DFA},                                // 250, 125, 100
        {Blend::kAddBehind, 0x80, 0xC8C8FF},                                // 300, 200, 200
    };
    for (const auto& test : cases) {
        StartPicture(4, 4, kBack);
        Rectangle(1, 1, 3, 3, kFront | test.opacity << 24, With(test.blend));
        CHECK(Take(4, 4).HasOnly(1, 1, 3, 3, test.result, kBack));
    }

    // Shapes are drawn in order, whatever they do to the picture.
    StartPicture(4, 4, 0);
    Rectangle(0, 0, 4, 4, 0x80000064, With(Blend::kAdd));      // 100
    Rectangle(0, 0, 4, 4, 0xC0000096, With(Blend::kMix));      // 1.5 * 150 - 0.5 * 100 = 175
    Rectangle(0, 0, 4, 4, 0x80000019, With(Blend::kTakeAway)); // 150
    Rectangle(0, 0, 4, 4, 0x40000032, With(Blend::kMix));      // 100
    CHECK(Take(4, 4).HasOnly(0, 0, 4, 4, 0x64, 0));
}

static void TestOpacity() {
    Use({1, 4, 3});
    // Which of an opacity below, at and above the level are drawn.
    const struct {
        OpacityTest test;
        bool isDrawn[3];
    } cases[] = {
        {OpacityTest::kNever, {false, false, false}}, {OpacityTest::kAll, {true, true, true}},
        {OpacityTest::kLess, {true, false, false}},   {OpacityTest::kLessOrSame, {true, true, false}},
        {OpacityTest::kSame, {false, true, false}},   {OpacityTest::kMoreOrSame, {false, true, true}},
        {OpacityTest::kMore, {false, false, true}},   {OpacityTest::kOther, {true, false, true}},
    };
    for (const auto& test : cases) {
        for (const int level : {0x01, 0x40, 0x80, 0xFE}) {
            StartPicture(3, 1, 0);
            Style style;
            style.opacityTest = test.test;
            style.opacity = level;
            for (int i = 0; i < 3; i++) {
                const float x = static_cast<float>(i);
                Rectangle(x, 0, x + 1, 1, 0xFF | static_cast<uint>(level - 1 + i) << 24, style);
            }
            const Picture picture = Take(3, 1);
            for (int i = 0; i < 3; i++) {
                CHECK(picture.Is(i, 0, test.isDrawn[i] ? 0xFF : 0));
            }
        }
    }

    // Every opacity of a texture times every one of a shape. What counts is the whole part of the result, at most 0xFF.
    uint colours[256];
    for (uint i = 0; i < 256; i++) {
        colours[i] = 0x808080 | i << 24;
    }
    const int texture = MakeTexture(colours, 256, 1);
    for (const int level : {1, 2, 0x7F, 0x80, 0xFF}) {
        StartPicture(256, 256, 0);
        Style style;
        style.texture = texture;
        style.opacityTest = OpacityTest::kMoreOrSame;
        style.opacity = level;
        for (uint row = 0; row < 256; row++) {
            const float top = static_cast<float>(row);
            Rectangle(0, top, 256, top + 1, 0xFF | row << 24, style);
        }
        const Picture picture = Take(256, 256);
        int wrong = 0;
        for (int y = 0; y < 256; y++) {
            for (int x = 0; x < 256; x++) {
                wrong += ((picture.At(x, y) & 0xFF) > 0x80) != (std::min(x * y / 0x80, 0xFF) >= level);
            }
        }
        CHECK(wrong == 0);
    }
    FreeTexture(texture);
}

static void TestDepth() {
    Use({1, 4, 3});
    constexpr float kStep = 1.0f / 65535;
    const struct {
        DepthTest test;
        bool isDrawn[3]; // when it's farther away, as near, and nearer
    } cases[] = {{DepthTest::kAll, {true, true, true}},
                 {DepthTest::kNearerOrSame, {false, true, true}},
                 {DepthTest::kNearer, {false, false, true}}};
    for (const auto& test : cases) {
        for (int i = 0; i < 3; i++) {
            StartPicture(2, 2, 0);
            Style style;
            style.depthTest = test.test;
            Rectangle(0, 0, 2, 2, 0x80000001, {}, 0.5f);
            Rectangle(0, 0, 2, 2, 0x80000002, style, 0.5f + kStep * static_cast<float>(i - 1));
            CHECK(Take(2, 2).HasOnly(0, 0, 2, 2, test.isDrawn[i] ? 2 : 1, 0));
        }
    }

    // Nothing is as near as a new picture's first shape. What an opacity test leaves out doesn't count.
    StartPicture(2, 2, 0);
    Style nearer, never;
    nearer.depthTest = DepthTest::kNearer;
    never.opacityTest = OpacityTest::kMore;
    never.opacity = 0x80;
    Rectangle(0, 0, 2, 2, 0x80000001, nearer, 0);
    Rectangle(0, 0, 2, 2, 0x80000002, never, 1);
    Rectangle(0, 0, 2, 1, 0x80000003, nearer, 0.5f);
    CHECK(Take(2, 2).HasOnly(0, 0, 2, 1, 3, 0));

    // A shape that doesn't hide what is farther away is still hidden by what is nearer.
    StartPicture(2, 2, 0);
    Style thin = nearer;
    thin.hidesFarther = false;
    Rectangle(0, 0, 2, 2, 0x80000001, thin, 0.5f);
    CHECK(Take(2, 2).HasOnly(0, 0, 2, 2, 1, 0));
    StartPicture(2, 2, 0);
    Rectangle(0, 0, 2, 2, 0x80000001, thin, 0.5f);
    Rectangle(0, 0, 2, 2, 0x80000002, nearer, 0.25f);
    Rectangle(0, 0, 2, 2, 0x80000003, thin, 0.125f);
    CHECK(Take(2, 2).HasOnly(0, 0, 2, 2, 2, 0));
}

static void TestTextures() {
    Use({1, 4, 3});
    const uint colours[] = {0x80000010, 0x80000020, 0x80000030, 0x80000040,
                            0x00001000, 0x40002000, 0x80003000, 0xFF004000};
    const int texture = MakeTexture(colours, 4, 2);
    CHECK(texture != 0);
    constexpr uint kPlain = 0x80808080;
    Style style;
    style.texture = texture;
    const auto draw = [&](float u0, float v0, float u1, float v1, uint colour) {
        const Corner corners[] = {
            {0, 0, 0, u0, v0, colour}, {8, 0, 0, u1, v0, colour}, {0, 4, 0, u0, v1, colour}, {8, 4, 0, u1, v1, colour}};
        DrawShape(corners, 4, style);
    };

    // Every pixel of the texture is 2 by 2 pixels large.
    StartPicture(8, 4, 0);
    draw(0, 0, 1, 1, kPlain);
    Picture picture = Take(8, 4);
    for (int y = 0; y < 4; y++) {
        for (int x = 0; x < 8; x++) {
            CHECK(picture.Is(x, y, colours[y / 2 * 4 + x / 2] & 0xFFFFFF));
        }
    }

    // The red times almost two, and an opacity of up to almost two, where 0xFF * 0xFF / 0x80 is limited to 0xFF.
    StartPicture(8, 4, 0x080808);
    style.blend = Blend::kMix;
    draw(0, 0, 1, 1, 0xFF8080FF);
    picture = Take(8, 4);
    CHECK(picture.Is(0, 0, 0x000038)); // 1.992 * 31.875 - 0.992 * 8 is 55.56
    CHECK(picture.Is(0, 2, 0x080808)); // no opacity
    CHECK(picture.Is(2, 2, 0x002000)); // 0.996 * 32 + 0.004 * 8 is 31.91
    CHECK(picture.Is(6, 2, 0x007800)); // 1.992 * 64 - 0.992 * 8 is 119.56
    style.blend = Blend::kReplace;

    // Half a pixel further, smoothing gives the texture's own colours, and between two of them their middle.
    style.isSmooth = true;
    StartPicture(8, 4, 0);
    draw(0.125f, 0.25f, 1.125f, 0.25f, kPlain); // the middle of the first pixel, then a half further each time
    picture = Take(8, 4);
    for (int i = 0; i < 8; i++) {
        CHECK(picture.Is(i, 1, static_cast<uint>(std::min(0x10 + i * 8, 0x40))));
    }
    style.isSmooth = false;

    // Outside of the texture are the colours at its ends, or the texture again.
    for (int i = 0; i < 4; i++) {
        style.repeatsAcross = (i & 1) != 0;
        style.repeatsDown = (i & 2) != 0;
        StartPicture(8, 4, 0);
        draw(-0.5f, -0.5f, 1.5f, 1.5f, kPlain); // two pixels of it on each side, and one above and below
        picture = Take(8, 4);
        for (int y = 0; y < 4; y++) {
            for (int x = 0; x < 8; x++) {
                const int column = style.repeatsAcross ? (x + 2) % 4 : std::clamp(x - 2, 0, 3);
                const int row = style.repeatsDown ? (y + 1) % 2 : std::clamp(y - 1, 0, 1);
                CHECK(picture.Is(x, y, colours[row * 4 + column] & 0xFFFFFF));
            }
        }
    }

    // A shape keeps a texture that is freed before the picture is shown. After that, there's nothing to draw with.
    StartPicture(8, 4, 0);
    draw(0, 0, 0.25f, 0.5f, kPlain);
    FreeTexture(texture);
    CHECK(Take(8, 4).HasOnly(0, 0, 8, 4, 0x10, 0));
    StartPicture(8, 4, 0);
    draw(0, 0, 1, 1, kPlain);
    CHECK(Take(8, 4).HasOnly(0, 0, 0, 0, 0, 0));
    FreeTexture(texture);
    CHECK(MakeTexture(colours, 0, 2) == 0 && MakeTexture(colours, 4, -1) == 0);
    const int other = MakeTexture(colours, 1, 1);
    CHECK(other != 0 && other != texture);
}

// Looks along z from the middle of a picture with 16 by 8 places. At a distance of 1, one unit has 16 places. The depth
// is 1 at the first distance, and 0 at the second one.
static MeshStyle View16(float nearest, float farthest) {
    const float slope = nearest / (farthest - nearest);
    MeshStyle style;
    const float matrix[] = {16, 0, 0, 0, 0, 16, 0, 0, 8, 4, -slope, 1, 0, 0, slope * farthest, 0};
    std::copy(std::begin(matrix), std::end(matrix), style.matrix);
    return style;
}

// A wall from one place to another on the ground, 200 units high. The texture goes from 0 to 1 along it.
static int MakeWall(float x0, float z0, float x1, float z1, uint colour0, uint colour1) {
    const MeshCorner corners[] = {{x0, -100, z0, 0, 0, colour0},
                                  {x0, 100, z0, 0, 1, colour0},
                                  {x1, -100, z1, 1, 0, colour1},
                                  {x1, 100, z1, 1, 1, colour1}};
    const uint numbers[] = {0, 1, 2, 2, 1, 3};
    return MakeMesh(corners, 4, numbers, 6);
}

static void TestMeshes() {
    Use({1, 4, 3});
    constexpr uint kFront = 0x80C08040, kBack = 0x302010;
    const auto take = [&](int mesh, const MeshStyle& style) {
        StartPicture(16, 8, kBack);
        DrawMesh(mesh, 0, 2, style);
        return Take(16, 8);
    };

    // 1 by 0.5 units at a distance of 2 have 8 by 4 places. The second triangle has the lower right half of them.
    const MeshCorner corners[] = {{-0.5f, -0.25f, 2, 0, 0, kFront},
                                  {0.5f, -0.25f, 2, 0, 0, kFront},
                                  {-0.5f, 0.25f, 2, 0, 0, kFront},
                                  {0.5f, 0.25f, 2, 0, 0, kFront}};
    const uint numbers[] = {0, 1, 2, 2, 1, 3};
    const int square = MakeMesh(corners, 4, numbers, 6);
    MeshStyle style = View16(0.5f, 100);
    CHECK(take(square, style).HasOnly(4, 2, 12, 6, kFront & 0xFFFFFF, kBack));
    StartPicture(16, 8, kBack);
    DrawMesh(square, 1, 1, style);
    Picture picture = Take(16, 8);
    CHECK(picture.Is(4, 2, kBack) && picture.Is(6, 3, kBack) && picture.Is(11, 5, kFront & 0xFFFFFF));

    // Half the red, 0.74 times the green, which is 94.72, and 1.5 times the blue, which is more than there can be.
    style.tint = {0.5f, 0.74f, 1.5f, 1};
    CHECK(take(square, style).Is(8, 4, 0xFF5F20));

    // The fog's share grows with the distance: 0, 1/4, 1/2 and 1 of it.
    style = View16(0.5f, 100);
    style.fogColour = 0x20;
    const struct {
        float start, end;
        uint result;
    } fogs[] = {{2, 4, 0xC08040}, {1, 5, 0x906038}, {1, 3, 0x604030}, {1, 2, 0x000020}, {0.5f, 1, 0x000020}};
    for (const auto& fog : fogs) {
        style.fogStart = fog.start;
        style.fogEnd = fog.end;
        CHECK(take(square, style).HasOnly(4, 2, 12, 6, fog.result, kBack));
    }
    // It leaves the opacity alone: half of 0x906038 and half of what was there.
    style.fogStart = 1;
    style.fogEnd = 5;
    style.tint.opacity = 0.5f;
    style.style.blend = Blend::kMix;
    CHECK(take(square, style).HasOnly(4, 2, 12, 6, 0x604024, kBack));

    // One of its triangles goes clockwise, and the other one the other way round. Seen from behind, it's the opposite.
    const uint both[] = {0, 1, 2, 1, 2, 3};
    const int mixed = MakeMesh(corners, 4, both, 6);
    style = View16(0.5f, 100);
    style.hidesBacks = true;
    picture = take(mixed, style);
    CHECK(picture.Is(5, 3, kFront & 0xFFFFFF) && picture.Is(6, 5, kBack) && picture.Is(11, 5, kBack));
    style.matrix[0] = -16;
    picture = take(mixed, style);
    CHECK(picture.Is(11, 3, kBack) && picture.Is(9, 5, kFront & 0xFFFFFF) && picture.Is(4, 5, kFront & 0xFFFFFF));
    FreeMesh(mixed);

    // What isn't between the nearest and the farthest distance is left out.
    CHECK(take(square, View16(1.99f, 2.01f)).HasOnly(4, 2, 12, 6, kFront & 0xFFFFFF, kBack));
    CHECK(take(square, View16(2.01f, 100)).HasOnly(0, 0, 0, 0, 0, kBack));
    CHECK(take(square, View16(0.5f, 1.99f)).HasOnly(0, 0, 0, 0, 0, kBack));

    // Something nearer hides it, whether that's a shape or a mesh. The depth at 2 is 99 / 98 * 0.5 - 1 / 98 = 0.49.
    style = View16(1, 99);
    style.style.depthTest = DepthTest::kNearer;
    for (const bool isNearer : {false, true}) {
        StartPicture(16, 8, kBack);
        Rectangle(0, 0, 8, 8, 0x80000001, {}, isNearer ? 0.5f : 0.49f);
        DrawMesh(square, 0, 2, style);
        picture = Take(16, 8);
        CHECK(picture.Is(5, 3, isNearer ? 1 : 0xC08040) && picture.Is(9, 3, 0xC08040));
    }
    FreeMesh(square);

    // A wall from (-0.5, 1) to (2, 4) goes from the left end of the picture to the right one. Halfway through the
    // picture is a fifth of its length. A quarter is at x = 9.14, a half at 12.8 and three quarters at 14.77. x = 9
    // counts as the quarter, because a texture is read a little to the right of its place. The red grows with the
    // length.
    const int wall = MakeWall(-0.5f, 1, 2, 4, 0x80000000, 0x800000A0);
    const uint texels[] = {0x80808010, 0x80808020, 0x80808030, 0x80808040};
    const int texture = MakeTexture(texels, 4, 1);
    style = View16(0.5f, 100);
    picture = take(wall, style);
    CHECK(picture.Is(0, 4, 0) && picture.Is(8, 0, 32) && picture.Is(12, 7, 69) && picture.Is(15, 3, 126));
    style.style.texture = texture;
    FreeMesh(wall);
    const int plain = MakeWall(-0.5f, 1, 2, 4, 0x80808080, 0x80808080);
    const auto isColumn = [&](int x, uint colour) { return picture.Is(x, 0, colour) && picture.Is(x, 7, colour); };
    picture = take(plain, style);
    for (int x = 0; x < 16; x++) {
        CHECK(isColumn(x, texels[x < 9 ? 0 : x < 13 ? 1 : x < 15 ? 2 : 3] & 0xFFFFFF));
    }
    // Moved by half of the texture, which repeats.
    style.moveU = 0.5f;
    style.style.repeatsAcross = true;
    picture = take(plain, style);
    for (int x = 0; x < 16; x++) {
        CHECK(isColumn(x, texels[x < 9 ? 2 : x < 13 ? 3 : x < 15 ? 0 : 1] & 0xFFFFFF));
    }

    // The ground, 1 unit below the viewer, from far behind to a distance of 10. It ends at y = 5.6.
    const MeshCorner ground[] = {{-900, 1, -50, 0, 0, kFront},
                                 {900, 1, -50, 0, 0, kFront},
                                 {-900, 1, 10, 0, 0, kFront},
                                 {900, 1, 10, 0, 0, kFront}};
    const int floor = MakeMesh(ground, 4, numbers, 6);
    CHECK(take(floor, View16(0.1f, 600)).HasOnly(0, 6, 16, 8, kFront & 0xFFFFFF, kBack));
    CHECK(take(floor, View16(0.00001f, 600)).HasOnly(0, 6, 16, 8, kFront & 0xFFFFFF, kBack));

    // A picture keeps a mesh that's freed before it's shown.
    StartPicture(16, 8, kBack);
    DrawMesh(floor, 0, 2, View16(0.1f, 600));
    FreeMesh(floor);
    CHECK(Take(16, 8).HasOnly(0, 6, 16, 8, kFront & 0xFFFFFF, kBack));
    FreeTexture(texture);

    // None of these are drawn.
    StartPicture(16, 8, kBack);
    DrawMesh(floor, 0, 2, View16(0.1f, 600));
    style = View16(0.5f, 100);
    DrawMesh(plain, 1, 2, style);
    DrawMesh(plain, -1, 1, style);
    DrawMesh(plain, 0, 0, style);
    style.style.texture = texture;
    DrawMesh(plain, 0, 2, style);
    CHECK(Take(16, 8).HasOnly(0, 0, 0, 0, 0, kBack));
    const uint tooHigh[] = {0, 1, 4};
    CHECK(MakeMesh(ground, 4, tooHigh, 3) == 0 && MakeMesh(ground, 4, numbers, 5) == 0);
    CHECK(MakeMesh(ground, 0, numbers, 0) == 0);
    FreeMesh(plain);

    // A wider picture in a higher resolution has more of it on both sides.
    Use({2, 16, 9});
    StartPicture(16, 8, kBack);
    const int wide = MakeMesh(corners, 4, numbers, 6);
    style = View16(0.5f, 100);
    style.matrix[0] = 40; // from -2 to 18
    DrawMesh(wide, 0, 2, style);
    picture = Take(16, 8);
    CHECK(picture.size.side == 5 && picture.HasOnly(1, 4, 41, 12, kFront & 0xFFFFFF, kBack));
    FreeMesh(wide);
}

// Places stay the same in a higher resolution, and a wider picture has more on both sides.
static void TestBends() {
    Use({1, 4, 3});
    constexpr uint kFront = 0x80C08040, kBack = 0x302010;
    // The same square as above, which faces right.
    const MeshCorner corners[] = {{-0.5f, -0.25f, 2, 0, 0, kFront},
                                  {0.5f, -0.25f, 2, 0, 0, kFront},
                                  {-0.5f, 0.25f, 2, 0, 0, kFront},
                                  {0.5f, 0.25f, 2, 0, 0, kFront}};
    const uint numbers[] = {0, 1, 2, 2, 1, 3};
    // Stays, moves right by 4 places, and turns right to down while it gets twice as large.
    const float bones[] = {1, 0, 0, 0, 0,  1, 0, 0, 0, 0, 1, 0, 0,    0, 0, 1, //
                           1, 0, 0, 0, 0,  1, 0, 0, 0, 0, 1, 0, 0.5f, 0, 0, 1, //
                           0, 2, 0, 0, -2, 0, 0, 0, 0, 0, 1, 0, 0,    0, 0, 1};
    MeshStyle style = View16(0.5f, 100);
    style.bones = bones;
    style.boneCount = 3;
    const auto take = [&](const MeshBend& left, const MeshBend& right) {
        const MeshBend bends[] = {left, right, left, right};
        const int mesh = MakeMesh(corners, bends, 4, numbers, 6);
        StartPicture(16, 8, kBack);
        DrawMesh(mesh, 0, 2, style);
        FreeMesh(mesh);
        return Take(16, 8);
    };
    const MeshBend stays = {{1, 0, 0}, {1, 0, 0}, {0, 0, 0}}, moves = {{1, 0, 0}, {1, 0, 0}, {1, 0, 0}};
    const MeshBend half = {{1, 0, 0}, {0.25f, 0.5f, 0.25f}, {0, 1, 0}}, turns = {{1, 0, 0}, {0, 0, 1}, {0, 0, 2}};
    CHECK(take(stays, stays).HasOnly(4, 2, 12, 6, kFront & 0xFFFFFF, kBack));
    CHECK(take(moves, moves).HasOnly(8, 2, 16, 6, kFront & 0xFFFFFF, kBack));
    CHECK(take(half, half).HasOnly(6, 2, 14, 6, kFront & 0xFFFFFF, kBack));
    CHECK(take(stays, moves).HasOnly(4, 2, 16, 6, kFront & 0xFFFFFF, kBack));
    CHECK(take(turns, turns).HasOnly(4, 0, 12, 8, kFront & 0xFFFFFF, kBack));

    // 0.25 from everywhere, and 0.25 of red and 0.5 of blue from the right. The light from the left is behind it.
    style.isLit = true;
    std::fill_n(style.everywhere, 3, 0.25f);
    style.lights[0] = {{-1, 0, 0}, 0.25f, 0, 0.5f};
    style.lights[2] = {{1, 0, 0}, 1, 1, 1};
    CHECK(take(stays, stays).HasOnly(4, 2, 12, 6, 0x902020, kBack));
    // Now it faces down, whatever its size is. From 0.6 to the side, that light has 0.8 of its strength.
    CHECK(take(turns, turns).HasOnly(4, 0, 12, 8, 0x302010, 0x302010));
    style.lights[1] = {{0.6f, -0.8f, 0}, 0.625f, 0.625f, 0.625f};
    CHECK(take(turns, turns).HasOnly(4, 0, 12, 8, 0x906030, kBack));
    // The tint comes after the light, and nothing gets brighter than full.
    std::fill_n(style.everywhere, 3, 3.0f);
    style.tint = {0.5f, 1, 1, 1};
    CHECK(take(stays, stays).Is(8, 4, 0xFFFF68));

    // Without all of its bones, it isn't drawn.
    style.boneCount = 1;
    CHECK(take(moves, moves).HasOnly(0, 0, 0, 0, 0, kBack));
    style.bones = nullptr;
    CHECK(take(stays, stays).HasOnly(0, 0, 0, 0, 0, kBack));
    const MeshBend tooMany[] = {stays, stays, stays, {{1, 0, 0}, {1, 0, 0}, {0, 0, kMostBones}}};
    CHECK(MakeMesh(corners, tooMany, 4, numbers, 6) == 0);
}

static void TestSizes() {
    const struct {
        View view;
        int width, height, side;
    } cases[] = {
        {{1, 4, 3}, 48, 12, 0},    {{2, 4, 3}, 96, 24, 0},   {{4, 4, 3}, 192, 48, 0},   {{1, 16, 9}, 64, 12, 8},
        {{3, 16, 9}, 192, 36, 24}, {{1, 4, 1}, 144, 12, 48}, {{2, 21, 9}, 168, 24, 36},
    };
    for (const auto& test : cases) {
        Use(test.view);
        const int scale = test.view.resolution;
        StartPicture(48, 12, 0x101010);
        Rectangle(-48, 0, 96, 12, 0x80202020); // everything
        Style middle;
        middle.keepsSides = true;
        Rectangle(-48, 0, 96, 12, 0x80404040, middle);
        Rectangle(10, 5, 20, 6, 0x80606060);
        const Picture picture = Take(48, 12);
        CHECK(picture.size.width == test.width && picture.size.height == test.height && picture.size.side == test.side);
        for (int y = 0; y < test.height; y++) {
            for (int x = 0; x < test.width; x++) {
                const int column = x - test.side;
                const bool isInside = column >= 10 * scale && column < 20 * scale && y >= 5 * scale && y < 6 * scale;
                const bool isSide = column < 0 || column >= 48 * scale;
                CHECK(picture.Is(x, y, isInside ? 0x606060 : isSide ? 0x202020 : 0x404040));
            }
        }
    }
    // Pixels in between, in a shape that isn't a whole number wider: 512 * 16 / 9 * 3 / 4 is 682.67.
    const Size size = Rendering::FindSize({1, 16, 9}, 512, 448);
    CHECK(size.width == 682 && size.height == 448 && size.side == 85);
}

// Draws the same shapes with both. Fewer than one in a thousand pixels may differ by more than a level, where an edge
// or a texture's pixel is rounded to the other side.
static void TestSame() {
    std::mt19937 random(20);
    const auto pick = [&](int count) { return static_cast<int>(random() % static_cast<unsigned>(count)); };
    const auto place = [&](int size) {
        return static_cast<float>(pick(size * 16 * 5 / 4)) / 16 - static_cast<float>(size) / 8;
    };
    constexpr int kWidth = 160, kHeight = 112;
    std::vector<uint> colours(64 * 32);
    for (std::size_t i = 0; i < colours.size(); i++) {
        const std::size_t x = i % 64, y = i / 64;
        colours[i] = static_cast<uint>(x * 4 | y * 8 << 8 | ((x ^ y) & 8 ? 0xC00000 : 0x200000) | x * 3 << 24);
    }
    SDL_GPUDevice* const card = device;
    for (int i = 0; i < 60; i++) {
        struct Drawn {
            std::vector<Corner> corners;
            Style style;
        };
        std::vector<Drawn> shapes;
        for (int k = 0; k < 12; k++) {
            Drawn shape;
            shape.style.texture = pick(3) == 0 ? 0 : 1;
            shape.style.isSmooth = pick(2) != 0;
            shape.style.repeatsAcross = pick(2) != 0;
            shape.style.repeatsDown = pick(2) != 0;
            shape.style.blend = static_cast<Blend>(pick(4));
            shape.style.opacityTest = pick(3) == 0 ? OpacityTest::kMoreOrSame : OpacityTest::kAll;
            shape.style.opacity = 0x20;
            shape.style.depthTest = static_cast<DepthTest>(pick(3));
            shape.style.keepsSides = pick(4) == 0;
            const int count = 3 + pick(4);
            for (int c = 0; c < count; c++) {
                shape.corners.push_back({place(kWidth), place(kHeight), static_cast<float>(pick(1000)) / 1000,
                                         static_cast<float>(pick(300)) / 200, static_cast<float>(pick(300)) / 200,
                                         static_cast<uint>(random())});
            }
            shapes.push_back(std::move(shape));
        }
        // Every other picture also has a mesh, some of it behind the viewer or beside the picture.
        std::vector<MeshCorner> corners;
        std::vector<uint> numbers;
        MeshStyle look;
        const auto between = [&](float low, float high) {
            return low + (high - low) * static_cast<float>(pick(4096)) / 4096;
        };
        for (int c = 0; c < 24; c++) {
            corners.push_back({between(-4, 4), between(-3, 3), between(-1, 9), between(-1, 2), between(-1, 2),
                               static_cast<uint>(random())});
        }
        // Half of the meshes bend.
        std::vector<MeshBend> bends;
        std::vector<float> bones;
        for (int c = 0; i % 4 == 1 && c < 24; c++) {
            const float first = between(0, 1), second = between(0, 1 - first);
            const auto bone = [&] { return static_cast<unsigned char>(pick(kMostBones)); };
            bends.push_back({{between(-1, 1), between(-1, 1), between(-1, 1)},
                             {first, second, 1 - first - second},
                             {bone(), bone(), bone()}});
        }
        for (int bone = 0; i % 4 == 1 && bone < kMostBones; bone++) {
            for (int part = 0; part < 16; part++) {
                const float rest = part % 5 == 0 ? 1.0f : 0.0f;
                bones.push_back(part % 4 == 3 ? rest : rest + between(-0.25f, 0.25f));
            }
        }
        for (int c = 0; c < 60; c++) {
            numbers.push_back(static_cast<uint>(pick(24)));
        }
        look.style = shapes[0].style;
        look.style.blend = static_cast<Blend>(pick(7));
        look.style.hidesFarther = pick(2) != 0;
        look.style.keepsSides = false;
        const float matrix[] = {120, 0, 0, 0, 0, 120, 0, 0, 80, 56, -0.0125f, 1, 0, 0, 0.1f, 0}; // from 0.1 to 8
        std::copy(std::begin(matrix), std::end(matrix), look.matrix);
        look.tint = {between(0, 2), between(0, 2), between(0, 2), between(0, 2)};
        look.moveU = between(0, 1);
        look.bones = bones.data();
        look.boneCount = static_cast<int>(bones.size() / 16);
        look.isLit = i % 8 == 1;
        for (Light& light : look.lights) {
            light = {{between(-1, 1), between(-1, 1), between(-1, 1)}, between(0, 1), between(0, 1), between(0, 1)};
        }
        look.everywhere[1] = 0.5f;
        look.fogStart = 1;
        look.fogEnd = pick(2) != 0 ? 7.0f : 1.0f;
        look.fogColour = 0x907050;
        // A triangle that multiplies what is in the picture by up to three does the same to a difference of a level,
        // and so does the next one that covers it. That's why there's only one.
        const bool brightens = look.style.blend >= Blend::kBrighten;
        const int triangles = brightens ? 1 : static_cast<int>(numbers.size()) / 3;

        const View view = {1 + i % 4, i % 3 == 0 ? 16 : 4, i % 3 == 0 ? 9 : 3};
        const auto draw = [&] {
            Use(view);
            const int texture = MakeTexture(colours.data(), 64, 32);
            StartPicture(kWidth, kHeight, 0x405060);
            for (Drawn& shape : shapes) {
                Style style = shape.style;
                style.texture = style.texture != 0 ? texture : 0;
                DrawShape(shape.corners.data(), static_cast<int>(shape.corners.size()), style);
            }
            if (i % 2 != 0) {
                const int mesh =
                    MakeMesh(corners.data(), bends.empty() ? nullptr : bends.data(), static_cast<int>(corners.size()),
                             numbers.data(), static_cast<int>(numbers.size()));
                look.style.texture = look.style.texture != 0 ? texture : 0;
                DrawMesh(mesh, 0, triangles, look);
                look.style.texture = look.style.texture != 0 ? 1 : 0;
                FreeMesh(mesh);
            }
            return Take(kWidth, kHeight);
        };
        const Picture drawn = draw();
        device = nullptr;
        const Picture expected = draw();
        device = card;
        const int close = i % 2 != 0 && brightens ? 3 : 1;
        std::size_t far = 0;
        for (std::size_t p = 0; p < drawn.colours.size(); p++) {
            far += Difference(drawn.colours[p], expected.colours[p]) > close ? 1 : 0;
        }
        std::printf("%d: %.3f%% of the pixels differ\n", i,
                    100.0 * static_cast<double>(far) / static_cast<double>(drawn.colours.size()));
        CHECK(far * 1000 < drawn.colours.size());
    }
}

// Whether the window waits until the display is ready for the next picture.
static bool WaitsForDisplay() {
    int count = 0;
    SDL_Window** windows = SDL_GetWindows(&count);
    int interval = 0;
    const bool isKnown = count == 1 && SDL_GetRenderVSync(SDL_GetRenderer(windows[0]), &interval);
    SDL_free(windows);
    return isKnown && interval == 1;
}

// The window shows the pictures. It has a device of its own.
static void TestWindow() {
    SDL_DestroyGPUDevice(device);
    device = nullptr;
    for (const bool usesCard : {true, false}) {
        CHECK(SetVideo({usesCard, 2, 16, 9}));
        CHECK(OpenWindow("Test"));
        CHECK(WaitsForDisplay());
        const View& view = Rendering::GetRenderer().view;
        CHECK(view.resolution == 2 && view.aspectWidth == 16 && view.aspectHeight == 9);
        for (int frame = 0; frame < 5; frame++) {
            StartPicture(48, 36, 0);
            Rectangle(-48, 0, 24, 36, 0x800000FF);
            Rectangle(24, 0, 96, 18, frame % 2 == 0 ? 0x8000FF00 : 0x80FF0000);
            ShowPicture();
            CHECK(UpdateWindow());
        }
        const std::string path =
            (std::filesystem::temp_directory_path() / ("ps2host-" + std::to_string(SDL_GetTicksNS()) + ".png"))
                .string();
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
    }
}

int main(int argc, char** argv) {
    const TestCase cases[] = {
        {"rectangles", TestRectangles}, {"triangles", TestTriangles}, {"blend", TestBlend},   {"opacity", TestOpacity},
        {"depth", TestDepth},           {"textures", TestTextures},   {"meshes", TestMeshes}, {"bends", TestBends},
        {"sizes", TestSizes},           {"same", TestSame},           {"window", TestWindow}};
    if (argc == 3 && std::strcmp(argv[2], "card") == 0) {
        device = OpenTestDevice(Rendering::kShaderFormat);
        argc = 2;
    }
    const int result = RunCase(cases, argc, argv);
    if (device) {
        Rendering::SetRenderer(nullptr);
        SDL_DestroyGPUDevice(device);
    }
    return result;
}
