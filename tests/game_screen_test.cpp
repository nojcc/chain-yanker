// Checks the pictures of a small made-up game: what is in front of what, which pixels are drawn, the kinds of texture,
// what a wide window shows on its sides, and the fades.
#include <algorithm>
#include <array>
#include <cstddef>
#include <iterator>
#include <string>
#include <utility>
#include <vector>

#include <SDL3/SDL_main.h>

#include "bindings/system.h"
#include "copy/copy.h"
#include "game_memory.h"
#include "game/draw.h"
#include "game/fade.h"
#include "game_frame.h"
#include "made_up_game.h"
#include "picture.h"
#include "ps2host/time.h"
#include "ps2host/video.h"

extern "C" {
#include "godhand/drawPrim.h"
#include "godhand/gameWork.h"
#include "godhand/gsPacket.h"
}

constexpr int kWidth = 512, kHeight = 448;
constexpr uint32_t kFull = 0x80000000;  // opacity
constexpr uint32_t kPlain = 0x80808080; // leaves a texture's colours as they are

static Picture sPicture;

// A frame draws what the one before it asked for.
static void RunFrames(int count) {
    for (int i = 0; i < count; i++) {
        RunFrameWithoutRoom();
    }
    sPicture = TakePicture();
}

static bool IsAll(uint32_t color, int tolerance = 1) {
    return std::all_of(sPicture.colors.begin(), sPicture.colors.end(),
                       [&](uint32_t pixel) { return Distance(pixel, color) <= tolerance; });
}

// Four corners, in the order that the game's functions take them in.
static float* MakeCorners(float left, float top, float right, float bottom, float depth) {
    float* const corners = Make<float>(16);
    for (int i = 0; i < 4; i++) {
        const float corner[4] = {i & 1 ? right : left, i & 2 ? bottom : top, depth, 1};
        std::copy_n(corner, 4, corners + i * 4);
    }
    return corners;
}

// Queues a rectangle in one colour, as high as the picture.
static void Queue(int left, int right, uint32_t color, int list, int priority, float depth = 1000,
                  cScrTexCfg* config = nullptr) {
    float* const corners = MakeCorners(static_cast<float>(left), 0, static_cast<float>(right), kHeight, depth);
    CHECK(Gp_draw_poly4(corners, static_cast<int>(color), 1, config, list, priority) != nullptr);
}

// Queues one with a texture.
static unsigned long long* QueueTexture(float* corners, uint32_t color, void* file, cScrTexCfg* config = nullptr,
                                        int list = 6) {
    void* const packet =
        Gp_draw_polyFT4(AddressOf(corners), color, 1, AddressOf(file), 0, 0, AddressOf(config), list, 1);
    CHECK(packet != nullptr);
    return static_cast<unsigned long long*>(packet);
}

static uint32_t ColorOf(int number) {
    return static_cast<uint32_t>(0x20 + number * 10) | static_cast<uint32_t>(0xE0 - number * 9) << 8 |
           static_cast<uint32_t>(number % 4 * 0x30) << 16;
}

static void TestOrder() {
    // Each one is in front of all that come before it here, whichever was queued first.
    const std::pair<int, int> shapes[] = {{0, 2}, {0, 1}, {1, 16}, {1, 15}, {1, 1}, {2, 1024}, {2, 1},
                                          {3, 6}, {3, 2}, {4, 13}, {4, 1},  {5, 9}, {5, 8},    {6, 9},
                                          {6, 8}, {7, 2}, {7, 1},  {8, 3},  {8, 1}};
    constexpr int kCount = static_cast<int>(std::size(shapes));
    for (const int first : {0, 5, 11}) {
        for (int i = 0; i < kCount; i++) {
            // Each one starts further to the right, where it's seen unless one before it is in front of it.
            const int number = (first + i * 7) % kCount;
            Queue(number * 8, kWidth, kFull | ColorOf(number), shapes[number].first, shapes[number].second);
        }
        RunFrames(1);
        for (int i = 0; i < kCount; i++) {
            CHECK(sPicture.At(i * 8, 0) == ColorOf(i) && sPicture.At(i * 8 + 7, kHeight - 1) == ColorOf(i));
        }
        CHECK(sPicture.At(kWidth - 1, 0) == ColorOf(kCount - 1));
    }
    RunFrames(1);
    CHECK(IsAll(0, 0));

    // In the same place, the first one is in front. A priority above the number of places is the last place.
    Queue(0, 8, kFull | 0xFF, 6, 3);
    Queue(0, 8, kFull | 0xFF00, 6, 3);
    Queue(8, 16, kFull | 0xFF, 7, 2);
    Queue(8, 16, kFull | 0xFF00, 7, 500);
    Queue(16, 24, kFull | 0xFF00, 7, 500);
    Queue(16, 24, kFull | 0xFF, 7, 2);
    // These don't exist.
    Queue(24, 32, kFull | 0xFF, 6, 0);
    Queue(32, 40, kFull | 0xFF, 10, 1);
    Queue(40, 48, kFull | 0xFF, -1, 1);
    // The last list is only for PAL.
    Queue(48, 56, kFull | 0xFF, 9, 1);
    RunFrames(1);
    CHECK(sPicture.At(0, 0) == 0xFF && sPicture.At(8, 0) == 0xFF && sPicture.At(16, 0) == 0xFF00);
    for (int x = 24; x < 64; x += 8) {
        CHECK(sPicture.At(x, 0) == 0);
    }
    const int mode = D_007474A0.mode;
    Queue(48, 56, kFull | 0xFF, 9, 1);
    D_007474A0.mode = GAMEWORK_MODE_PAL;
    RunFrames(1);
    D_007474A0.mode = mode;
    CHECK(sPicture.At(48, 0) == 0xFF);

    // A flag leaves out three of the lists. It counts when a frame starts to fill them.
    D_007474A0.flags |= GAMEWORK_SKIP_PKT_1_3;
    RunFrames(1);
    D_007474A0.flags &= ~GAMEWORK_SKIP_PKT_1_3;
    for (int list = 0; list < 5; list++) {
        Queue(list * 8, list * 8 + 8, kFull | 0xFF, list, 1);
    }
    RunFrames(1);
    for (int list = 0; list < 5; list++) {
        CHECK(sPicture.At(list * 8, 0) == (list >= 1 && list <= 3 ? 0u : 0xFFu));
    }
}

// What is farther away stays hidden, unless the depth doesn't count.
static void TestDepth() {
    cScrTexCfg& config = *Make<cScrTexCfg>();
    config.mode = SCR_TEX_TEST;
    config.test = GS_SET_TEST(0, 0, 0, 0, 0, 0, 1, GS_ZTST_ALWAYS);
    cScrTexCfg& never = *Make<cScrTexCfg>();
    never.mode = SCR_TEX_TEST;
    never.test = GS_SET_TEST(0, 0, 0, 0, 0, 0, 1, 0);
    Queue(0, 40, kFull | 0xFF, 6, 5, 2000);
    Queue(8, 16, kFull | 0xFF00, 6, 4, 1999);
    Queue(16, 24, kFull | 0xFF00, 6, 4, 2000);
    Queue(24, 32, kFull | 0xFF00, 6, 4, 1999, &config);
    Queue(32, 40, kFull | 0xFF00, 6, 4, 3000, &never);
    RunFrames(1);
    CHECK(sPicture.At(8, 0) == 0xFF && sPicture.At(16, 0) == 0xFF00);
    CHECK(sPicture.At(24, 0) == 0xFF00 && sPicture.At(32, 0) == 0xFF);
}

// Pixels of 8 bits, whose value says which quarter of the image they are in.
static Bytes MakeQuarters(int size) {
    Bytes pixels;
    for (int i = 0; i < size * size; i++) {
        pixels.push_back(static_cast<unsigned char>(i % size * 2 / size + i / size * 2 / size * 2));
    }
    return pixels;
}

static unsigned char* Load(const Bytes& file) {
    unsigned char* const place = Make<unsigned char>(file.size());
    std::copy(file.begin(), file.end(), place);
    return place;
}

// The colours in the middle of each quarter of a square of 64 by 64 pixels.
static std::vector<uint32_t> ReadQuarters(int left, int top) {
    return {sPicture.At(left + 16, top + 16), sPicture.At(left + 48, top + 16), sPicture.At(left + 16, top + 48),
            sPicture.At(left + 48, top + 48)};
}

static void TestTextures() {
    const std::vector<uint32_t> colors = {0x102030, 0x405060, 0x708090, 0xA0B0C0};
    Bytes palette(1024);
    for (size_t i = 0; i < 4; i++) {
        Put32(&palette, i * 4, colors[i] | kFull);
    }
    unsigned char* const file = Load(MakeImage(5, 32, 32, MakeQuarters(32), palette));
    float* const corners = MakeCorners(0, 0, 64, 64, 1000);
    QueueTexture(corners, kPlain, file);
    // A part of the texture, and all of it with a place for each corner, which turns it around
    cScrTexCfg& part = *Make<cScrTexCfg>();
    part.mode = SCR_TEX_RECT;
    part.u0 = part.v0 = 0;
    part.u1 = part.v1 = 0.5f;
    QueueTexture(MakeCorners(64, 0, 128, 64, 1000), kPlain, file, &part);
    cScrTexCfg& turned = *Make<cScrTexCfg>();
    turned.mode = TEX_CORNERS;
    const float places[8] = {1, 1, 0, 1, 1, 0, 0, 0};
    std::memcpy(reinterpret_cast<char*>(&turned) + offsetof(cScrTexCfg, u0), places, sizeof(places));
    QueueTexture(MakeCorners(128, 0, 192, 64, 1000), kPlain, file, &turned);
    // More than the texture has: the same again on each side, or the colours at its ends
    cScrTexCfg& more = *Make<cScrTexCfg>();
    more.mode = SCR_TEX_RECT;
    more.u0 = more.v0 = -1;
    more.u1 = more.v1 = 3;
    QueueTexture(MakeCorners(192, 0, 448, 256, 1000), kPlain, file, &more);
    cScrTexCfg& ends = *Make<cScrTexCfg>();
    ends = more;
    ends.mode |= TEX_CLAMP;
    ends.unk38[8] = 1 | 1 << 2; // for both directions
    QueueTexture(MakeCorners(192, 256, 384, 448, 1000), kPlain, file, &ends);
    // Half of its red, a quarter of its green and none of its blue, half as opaque as before
    Queue(0, 64, kFull | 0x808080, 1, 1);
    QueueTexture(MakeCorners(0, 64, 64, 128, 1000), 0x40002040, file);
    RunFrames(1);
    CHECK(ReadQuarters(0, 0) == colors);
    CHECK((ReadQuarters(64, 0) == std::vector<uint32_t>(4, colors[0])));
    CHECK((ReadQuarters(128, 0) == std::vector<uint32_t>{colors[3], colors[2], colors[1], colors[0]}));
    for (int i = 0; i < 16; i++) {
        CHECK(ReadQuarters(192 + i % 4 * 64, i / 4 * 64) == colors);
    }
    const auto end = [&](int x, int y) { return sPicture.At(192 + x, 256 + y); };
    CHECK(end(10, 10) == colors[0] && end(180, 10) == colors[1] && end(10, 180) == colors[2]);
    CHECK(end(180, 180) == colors[3] && end(60, 100) == colors[2] && end(80, 60) == colors[1]);
    for (int i = 0; i < 4; i++) {
        const uint32_t red = colors[static_cast<size_t>(i)] & 0xFF, green = colors[static_cast<size_t>(i)] >> 8 & 0xFF;
        const uint32_t expected = (red / 2 + 0x80) / 2 | (green / 4 + 0x80) / 2 << 8 | 0x400000;
        CHECK(Distance(ReadQuarters(0, 64)[static_cast<size_t>(i)], expected) <= 1);
    }

    // The game can change a texture, or load another one to its place.
    Put32(&palette, 0, 0xFFFFFF | kFull);
    std::copy(palette.begin(), palette.begin() + 4, file + 0x40 + 32 * 32);
    file[0x40 + 32 * 32 - 1] = 2; // the last pixel
    QueueTexture(corners, kPlain, file);
    RunFrames(1);
    CHECK((ReadQuarters(0, 0) == std::vector<uint32_t>{0xFFFFFF, colors[1], colors[2], colors[3]}));
    CHECK(Distance(sPicture.At(63, 63), colors[2]) <= 1);
}

// Every kind of file that a texture can be in, each in a colour of its own.
static void TestKinds() {
    constexpr int kKinds = 6;
    const auto makePalette = [](int number, size_t size) {
        Bytes palette(size);
        Put32(&palette, 5 * 4, ColorOf(number) | kFull);
        return palette;
    };
    const auto isArranged = [](Bytes image) {
        image[3] = '3';
        image[5] = 6;
        return image;
    };
    const Bytes files[kKinds] = {
        MakeImage(4, 32, 16, Bytes(32 * 16 / 2, 0x55), makePalette(0, 64)),
        MakeImage(5, 16, 16, Bytes(16 * 16, 5), makePalette(1, 1024), true),
        isArranged(MakeImage(4, 128, 128, Bytes(8192, 0x55), makePalette(2, 64))),
        isArranged(MakeImage(5, 128, 64, Bytes(8192, 5), makePalette(3, 1024))),
        MakePrepared(6, 5, 4, MakeUpload(0, 1, 64, 32, Bytes(8192, 0x55)),
                     {MakeUpload(0, 1, 16, 16, makePalette(4, 1024))}),
        MakePrepared(7, 6, 8, MakeUpload(0, 1, 64, 32, Bytes(8192, 5)),
                     {MakeUpload(0, 1, 16, 16, makePalette(5, 1024))}),
    };
    for (int i = 0; i < kKinds; i++) {
        const float left = static_cast<float>(i * 8);
        QueueTexture(MakeCorners(left, 0, left + 8, 8, 1000), kPlain, Load(files[i]));
    }
    // What can't be a texture isn't drawn, even at the very end of the memory.
    QueueTexture(MakeCorners(kKinds * 8, 0, kKinds * 8 + 8, 8, 1000), kPlain, Load(Pattern(200, 3)));
    QueueTexture(MakeCorners(kKinds * 8, 0, kKinds * 8 + 8, 8, 1000), kPlain, PointerTo(PS2_MAIN_SIZE - 8));
    RunFrames(1);
    for (int i = 0; i < kKinds; i++) {
        CHECK(sPicture.At(i * 8, 0) == ColorOf(i) && sPicture.At(i * 8 + 7, 7) == ColorOf(i));
    }
    CHECK(sPicture.At(kKinds * 8, 0) == 0);
}

// A texture stays the same as long as it's in memory and in use, wherever it is.
static void TestReuse() {
    Bytes palette(64);
    Put32(&palette, 0, kFull | 0x123456);
    const Bytes image = MakeImage(4, 8, 8, Bytes(32), palette);
    unsigned char* const file = Load(image);
    const int number = Draw_FindTexture(file);
    CHECK(number != 0 && Draw_FindTexture(Load(image)) == number);
    for (int i = 0; i < 3; i++) {
        RunFrames(10);
        CHECK(Draw_FindTexture(file) == number);
    }
    RunFrames(11);
    const int other = Draw_FindTexture(file);
    CHECK(other != 0 && other != number);
    Draw_FreeTextures();
    CHECK(Draw_FindTexture(file) != other);
}

// The game's code changes the test of a shape that is already queued.
static void TestLateTest() {
    Bytes palette(1024);
    for (uint32_t i = 0; i < 4; i++) {
        Put32(&palette, i * 4, 0x00FF00 | i << 24); // times 0xFF / 0x80, their opacities are 0, 1, 3 and 5
    }
    unsigned char* const file = Load(MakeImage(5, 32, 32, MakeQuarters(32), palette));
    for (const bool isLate : {false, true}) {
        // The red one is in front of the texture. The blue one is between them, so it's only seen where the texture was
        // drawn all the same.
        Queue(0, 64, kFull | 0x0000FF, 1, 1, 3000);
        unsigned long long* const packet = QueueTexture(MakeCorners(0, 0, 64, 64, 1000), 0xFFFFFFFF, file, nullptr, 2);
        if (isLate) {
            packet[POLY_FT4_TEST] = SCR_PKT_TAG; // any depth, but an opacity above 1
        }
        Queue(0, 64, kFull | 0xFF0000, 3, 1, 2000);
        RunFrames(1);
        const uint32_t seen = isLate ? 0xFF0000 : 0x0000FF;
        CHECK((ReadQuarters(0, 0) == std::vector<uint32_t>{0x0000FF, 0x0000FF, seen, seen}));
    }
}

// (new - old) * opacity / 0x80 + old, for each part of the colour.
static uint32_t Mix(uint32_t before, uint32_t color) {
    uint32_t result = 0;
    for (int shift = 0; shift < 24; shift += 8) {
        const int from = static_cast<int>(before >> shift & 0xFF), to = static_cast<int>(color >> shift & 0xFF);
        const int value = ((to - from) * static_cast<int>(color >> 24) >> 7) + from;
        result |= static_cast<uint32_t>(std::clamp(value, 0, 255)) << shift;
    }
    return result;
}

static void TestFade() {
    constexpr uint32_t kBack = 0x6080A0;
    D_007474A0.bgColor = kBack;
    D_007474A0.frameShift = 0;
    RunFrames(2);
    CHECK(IsAll(kBack, 0) && classFADE_status(&D_00747470) == 0);

    // To black in 5 frames. The opacity of 0, 0x33, 0x66 and so on goes past 0x80, where it's black already.
    classFADE_start(&D_00747470, 0, 2 | 8, 0, 0, 0xFF000000, 5);
    const uint32_t expected[] = {0x6080A0, 0x394D60, 0x131A20, 0, 0, 0, 0};
    RunFrameWithoutRoom();
    for (int i = 0; i < 7; i++) {
        CHECK(classFADE_status(&D_00747470) == (i < 5 ? 1 | 2 | 8 : 1 | 2 | 4 | 8));
        RunFrames(1);
        CHECK(IsAll(expected[i]));
        CHECK(Mix(kBack, static_cast<uint32_t>(i < 5 ? i * 0x33 : 0xFF) << 24) == expected[i]);
    }

    // Back, which ends by itself. Halfway between two colours, both the colour and the opacity change.
    classFADE_start(&D_00747470, 0, 8, 0, 0x80102030, 0x00302010, 4);
    int left = 4;
    RunFrameWithoutRoom();
    for (const uint32_t color : {0x80102030u, 0x60182028u, 0x40202020u, 0x20282018u, 0x00302010u}) {
        CHECK(classFADE_status(&D_00747470) == (left-- > 0 ? 1 | 8 : 0));
        RunFrames(1);
        CHECK(IsAll(Mix(kBack, color)));
    }
    CHECK(classFADE_status(&D_00747470) == 0);
    RunFrames(1);
    CHECK(IsAll(kBack, 0));

    // The other two kinds add the colour to the picture, or take it away, whatever its opacity is.
    classFADE_start(&D_00747470, 0, 2 | 8, 1, 0x80304050, 0x80304050, 1);
    RunFrames(2);
    CHECK(IsAll(0x90C0F0));
    classFADE_start(&D_00747470, 0, 2 | 8, 2, 0x2090A010, 0x2090A010, 1);
    RunFrames(2);
    CHECK(IsAll(0x000090));

    // One flag hides a fade without ending it.
    D_007474A0.flags5E0 |= 0x80000000u >> 14;
    RunFrames(2);
    CHECK(IsAll(kBack, 0) && classFADE_status(&D_00747470) != 0);
    D_007474A0.flags5E0 &= ~(0x80000000u >> 14);
    RunFrames(2);
    CHECK(IsAll(0x000090));
    classFADE_kill(&D_00747470);
    RunFrames(2);
    CHECK(IsAll(kBack, 0) && classFADE_status(&D_00747470) == 0);

    // At 60 frames a second, a fade takes twice as many.
    D_007474A0.frameShift = 1;
    classFADE_start(&D_00747470, 0, 8, 0, 0, 0x80000000, 3);
    int frames = 0;
    while (classFADE_status(&D_00747470) != 0 && frames < 20) {
        RunFrameWithoutRoom();
        frames++;
    }
    RunFrames(1);
    CHECK(frames == 7 && IsAll(0));
    D_007474A0.frameShift = 0;
    D_007474A0.bgColor = 0;
}

// In a wide window, what a 4:3 one shows stays the same and in the middle. Next to it, there are only the background
// and what is in one colour, such as a fade.
static void TestWide() {
    Bytes palette(1024);
    for (uint32_t i = 0; i < 4; i++) {
        Put32(&palette, i * 4, ColorOf(static_cast<int>(i)) | kFull);
    }
    unsigned char* const file = Load(MakeImage(5, 32, 32, MakeQuarters(32), palette));
    constexpr uint32_t kBack = 0x204060;
    D_007474A0.bgColor = kBack;
    const auto draw = [&](uint32_t color) {
        classFADE_start(&D_00747470, 0, 2 | 8, 0, color, color, 1);
        RunFrames(2);
        // This is wider than any of the pictures here.
        QueueTexture(MakeCorners(-600, 40, 1112, 400, 1000), kPlain, file);
        RunFrames(1);
        classFADE_kill(&D_00747470);
    };
    for (const uint32_t color : {0u, 0x40000000u, 0xFF000000u}) {
        draw(color);
        const Picture narrow = sPicture;
        CHECK(narrow.width == kWidth && narrow.side == 0);
        CHECK(Distance(narrow.At(100, 100), Mix(ColorOf(0), color)) <= 1);
        for (const auto& [across, down, width] : {std::array{16, 9, 682}, std::array{4, 1, 1536}}) {
            Draw_FreeTextures();
            Ps2Host::Rendering::SetRenderer(Ps2Host::Rendering::MakeProcessorRenderer({1, across, down}));
            draw(color);
            CHECK(sPicture.width == width && sPicture.height == kHeight && sPicture.side == (width - kWidth) / 2);
            int wrong = 0;
            for (int y = 0; y < kHeight; y++) {
                for (int x = 0; x < width; x++) {
                    const int column = x - sPicture.side;
                    const bool isSide = column < 0 || column >= kWidth;
                    wrong += isSide ? Distance(sPicture.At(x, y), Mix(kBack, color)) > 1
                                    : sPicture.At(x, y) != narrow.At(column, y);
                }
            }
            CHECK(wrong == 0);
            Draw_FreeTextures();
            Ps2Host::Rendering::SetRenderer(nullptr);
        }
    }
    D_007474A0.bgColor = 0;
}

// The fades that the program can repeat go to black and back.
static void TestRepeat() {
    std::vector<uint32_t> colors;
    // One corner of the picture is enough here.
    D_003C1180 = 64;
    D_003C118C = 32;
    Game_RepeatFades(true);
    RunFrames(2);
    for (int i = 0; i < 100; i++) {
        RunFrames(1);
        const uint32_t color = sPicture.At(20, 20);
        if (colors.empty() || colors.back() != color) {
            colors.push_back(color);
        }
    }
    const uint32_t back = 0x905030;
    CHECK(std::count(colors.begin(), colors.end(), 0u) == 2 && std::count(colors.begin(), colors.end(), back) >= 2);
    Game_RepeatFades(false);
    D_003C1180 = kWidth;
    D_003C118C = kHeight;
    RunFrames(3);
    CHECK(IsAll(back, 0));

    // The window shows that colour too.
    CHECK(Ps2Host::UpdateWindow());
    const std::string path = (sFolder / "window.png").string();
    CHECK(Ps2Host::SaveWindowImage(path.c_str()));
    SDL_Surface* window = SDL_LoadPNG(path.c_str());
    CHECK(window != nullptr);
    for (const auto& [x, y] : {std::pair{5, 20}, {480, 360}, {955, 700}}) {
        Uint8 r = 0, g = 0, b = 0;
        CHECK(SDL_ReadSurfacePixel(window, x, y, &r, &g, &b, nullptr));
        CHECK(r == 0x30 && g == 0x50 && b == 0x90);
    }
    SDL_DestroySurface(window);
}

int main(int, char**) {
    if (!StartPs2()) {
        return 1;
    }
    Ps2Host::SkipWaits(true);
    Ps2Host::RunHeadless();
    MakeFolder();
    const Bytes font = MakeImage(4, 256, 24, Bytes(256 * 24 / 2), Bytes(64));
    const Bytes files[] = {Pattern(300, 1), Bytes(400), Pattern(500, 3), Pattern(600, 4), Pattern(700, 5), font};
    const std::string names[] = {StartupFile(2),    StartupFile(4),      StartupFile(1),
                                 ObjectFile(0x100), ObjectFile(kObject), kFont};
    std::vector<std::pair<std::string, uint32_t>> list;
    for (size_t i = 0; i < 6; i++) {
        list.push_back({names[i], static_cast<uint32_t>(files[i].size())});
    }
    Save("_DATA.AFS", MakeAfs({std::begin(files), std::end(files)}));
    Save("GODHAND.FST", MakeListOf(list));
    Save("SLUS_215.03", MakeGameProgram());
    std::string error;
    CHECK(Copy::OpenGame(sFolder.string(), &error));
    CHECK(Ps2Host::OpenWindow("Test"));
    CHECK(Game_Start());
    RunFrames(2);
    CHECK(sPicture.width == kWidth && sPicture.height == kHeight && IsAll(0, 0));
    TestOrder();
    TestDepth();
    TestTextures();
    TestKinds();
    TestReuse();
    TestLateTest();
    TestFade();
    TestWide();
    TestRepeat();
    Game_Stop();
    Ps2Host::CloseWindow();
    Copy::CloseGame();
    return Finish();
}
