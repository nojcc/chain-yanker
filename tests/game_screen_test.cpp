// Checks the screen of a small made-up game: how the display is set up, how the picture
// is copied to the buffer that's shown, and the fades.
#include <algorithm>
#include <functional>
#include <string>
#include <utility>
#include <vector>

#include <SDL3/SDL_main.h>

#include "bindings/graphics.h"
#include "bindings/graphics_packets.h"
#include "copy/copy.h"
#include "game_memory.h"
#include "game/draw.h"
#include "game/fade.h"
#include "game/game.h"
#include "graphics/memory.h"
#include "made_up_game.h"
#include "ps2host/time.h"
#include "ps2host/video.h"

extern "C" {
#include "godhand/gameWork.h"
#include "godhand/gsPacket.h"
}

using U64 = unsigned long long;
constexpr int kWidth = 512, kHeight = 448;
const Ps2Host::Buffer kShown = {0, 8, Ps2Host::kColour32};
const Ps2Host::Buffer kDrawn = {0x70 * 32, 8, Ps2Host::kColour32};

static uint32_t Read(const Ps2Host::Buffer& buffer, int x, int y) {
    return ReadPixel(buffer, x, y) & 0xFFFFFF;
}

static bool IsAll(const Ps2Host::Buffer& buffer, uint32_t colour) {
    for (int y = 0; y < kHeight; y++) {
        for (int x = 0; x < kWidth; x++) {
            if (Read(buffer, x, y) != colour) {
                return false;
            }
        }
    }
    return true;
}

// The registers that choose what is shown, for each kind of signal.
static void TestSignals() {
    const auto display = [](U64 x, U64 y, U64 repeats, U64 width, U64 height) {
        return x | y << 12 | (repeats - 1) << 23 | (width - 1) << 32 | (height - 1) << 44;
    };
    const auto check = [](int inter, int signal, int isFrame, short w, short h, U64 mode, U64 expected) {
        U64 env[5] = {1, 1, 1, 1, 1};
        sceGsResetGraph(0, static_cast<short>(inter), static_cast<short>(signal), static_cast<short>(isFrame));
        sceGsSetDefDispEnv(env, 0, w, h, 0, 0);
        CHECK(env[0] == 0x66 && env[1] == mode && env[2] == static_cast<U64>((w + 63) / 64) << 9 && env[4] == 0);
        CHECK(env[3] == expected);
    };
    // 2560 units of the signal make a line, so 512 pixels take 5 each and 640 take 4.
    check(1, 2, 0, 512, 448, 1, display(0x27C, 50, 5, 2560, 448));
    check(1, 2, 1, 640, 224, 3, display(0x27C, 50, 4, 2560, 448));
    check(0, 2, 0, 640, 224, 2, display(0x27C, 25, 4, 2560, 224));
    check(1, 3, 0, 512, 512, 1, display(0x290, 72, 5, 2560, 512));
    check(0, 3, 0, 512, 256, 2, display(0x290, 36, 5, 2560, 256));
    check(0, 0x50, 0, 640, 480, 2, display(0x138, 35, 2, 1280, 480));

    // Emptying the queue changes nothing.
    sceGsResetGraph(1, 0, 3, 1);
    U64 env[5];
    sceGsSetDefDispEnv(env, 0, 640, 480, 2, 3);
    CHECK(env[1] == 2 && env[3] == display(0x138 + 4, 38, 2, 1280, 480));
    sceGsResetGraph(0, 1, 2, 0);
}

static void TestRegisters() {
    D_007474A0.bgColor = 0x332211;
    D_007474A0.unk57C = 3;
    D_007474A0.unk580 = -2;
    Game_RunFrame();
    const U64* const all = reinterpret_cast<const U64*>(&D_007474A0.pad218[0x220 - 0x218]);
    for (const int i : {0, 5}) {
        CHECK(all[i] == 0x66 && all[i + 1] == 1 && all[i + 2] == 8 << 9);
        CHECK(all[i + 3] == ((0x27C + 3) | (50 - 2) << 12 | 4 << 23 | 2559ull << 32 | 447ull << 44));
    }
    // Where to draw, for both frames and both contexts: the buffer, the depth buffer, the place of the middle and the
    // area.
    for (const int i : {12, 28, 58, 74}) {
        CHECK(all[i] == (0x70 | 8 << 16) && all[i + 2] == (0xF8 | 0xAull << 24));
        CHECK(all[i + 4] == ((2048 - 256) * 16 | (2048ull - 224) * 16 << 32));
        CHECK(all[i + 6] == (511ull << 16 | 447ull << 48));
    }
    CHECK(all[48] == (0x332211 | 0x3F800000ull << 32) && all[94] == all[48]);
    D_007474A0.unk57C = D_007474A0.unk580 = 0;
    // The next picture starts out in this colour.
    Game_RunFrame();
    CHECK(IsAll(kDrawn, 0x332211));
}

// An image goes into video memory and comes back. The packets are the ones that Sony's library makes.
static void TestImages() {
    U64* const packet = Make<U64>(14);
    std::vector<unsigned char> image(1024 + 16);
    for (size_t i = 0; i < image.size(); i++) {
        image[i] = static_cast<unsigned char>(i * 7 + i / 256);
    }
    // How many times 16 bytes there are in 32 by 8 pixels of each format.
    const std::pair<short, int> formats[] = {{0x00, 64}, {0x30, 64}, {0x01, 48}, {0x31, 48}, {0x02, 32},
                                             {0x0A, 32}, {0x32, 32}, {0x3A, 32}, {0x13, 16}, {0x1B, 16},
                                             {0x14, 8},  {0x24, 8},  {0x2C, 8}};
    for (const auto& [format, size] : formats) {
        const U64 bits = static_cast<U64>(format);
        CHECK(sceGsSetDefLoadImage(packet, 0x2000, 1, format, 8, 4, 32, 8) == 6);
        const U64 load[] = {4 | 1ull << 60,
                            0xE,
                            0x2000ull << 32 | 1ull << 48 | bits << 56,
                            0x50,
                            8ull << 32 | 4ull << 48,
                            0x51,
                            32 | 8ull << 32,
                            0x52,
                            0,
                            0x53,
                            static_cast<U64>(size) | 1 << 15 | 2ull << 58,
                            0};
        CHECK(std::equal(std::begin(load), std::end(load), packet));
        CHECK(sceGsExecLoadImage(packet, image.data()) == 0);

        CHECK(sceGsSetDefStoreImage(packet, 0x2000, 1, format, 8, 4, 32, 8) == 7);
        const U64 store[] = {0x06008000ull << 32,
                             0x13000000 | 0x50000006ull << 32,
                             5 | 1 << 15 | 1ull << 60,
                             0xE,
                             0x2000 | 1 << 16 | bits << 24,
                             0x50,
                             8 | 4 << 16,
                             0x51,
                             32 | 8ull << 32,
                             0x52,
                             0,
                             0x61,
                             1,
                             0x53};
        CHECK(std::equal(std::begin(store), std::end(store), packet));
        std::vector<unsigned char> back(image.size(), 0xEE);
        CHECK(sceGsExecStoreImage(packet, back.data()) == 0);
        const auto end = static_cast<std::ptrdiff_t>(size) * 16;
        CHECK(std::equal(back.begin(), back.begin() + end, image.begin()));
        CHECK(std::all_of(back.begin() + end, back.end(), [](unsigned char byte) { return byte == 0xEE; }));
    }
    // Only the bytes of the image are written, even if they aren't a multiple of 16.
    unsigned char bytes[16] = {};
    sceGsSetDefStoreImage(packet, 0x2000, 1, 0x2C, 8, 4, 5, 1);
    CHECK(sceGsExecStoreImage(packet, bytes) == 0);
    CHECK(bytes[0] == image[0] && bytes[1] == image[1] && bytes[2] == 0 && bytes[3] == 0);
    // One packet can't hold more than 512 KB.
    CHECK(sceGsSetDefLoadImage(packet, 0, 8, 0, 0, 0, 512, 255) == 6);
    CHECK(sceGsSetDefLoadImage(packet, 0, 8, 0, 0, 0, 512, 256) == 0);
}

// The copy that's shown is a half of the line, and a quarter of one above it and one below.
static void TestCopy() {
    // Stands in for a picture: one that's different in each line and column.
    const auto level = [](int x, int y) { return static_cast<uint32_t>((y * 37 + x * 5) % 256); };
    const auto draw = [&] {
        for (int y = 0; y < kHeight; y++) {
            for (int x = 0; x < kWidth; x++) {
                WritePixel(kDrawn, x, y, level(x, y) | (255 - level(x, y)) << 8);
            }
        }
    };
    const auto check = [&](const std::function<uint32_t(int, int, bool)>& expected) {
        int wrong = 0;
        for (int y = 0; y < kHeight; y++) {
            for (int x = 0; x < kWidth; x++) {
                wrong += Read(kShown, x, y) != (expected(x, y, false) | expected(x, y, true) << 8);
            }
        }
        CHECK(wrong == 0);
    };
    const auto at = [&](int x, int y, bool isGreen) {
        return y < 0 || y >= kHeight ? 0 : isGreen ? 255 - level(x, y) : level(x, y);
    };
    const int distance = static_cast<int>(kLayerDistance);
    draw();
    Game_RunFrame();
    check([&](int x, int y, bool isGreen) {
        return at(x, y, isGreen) / 2 + at(x, y - distance, isGreen) / 4 + at(x, y + distance, isGreen) / 4;
    });

    // A flag leaves the picture as it is. The packet that is waiting was made before it.
    D_007474A0.flags5D8 |= 0x8000;
    Game_RunFrame();
    draw();
    Game_RunFrame();
    check(at);
    D_007474A0.flags5D8 &= ~0x8000u;
}

// (new - old) * opacity / 0x80 + old, for each part of the colour.
static uint32_t Mix(uint32_t before, uint32_t colour) {
    uint32_t result = 0;
    for (int shift = 0; shift < 24; shift += 8) {
        const int from = static_cast<int>(before >> shift & 0xFF), to = static_cast<int>(colour >> shift & 0xFF);
        const int value = ((to - from) * static_cast<int>(colour >> 24) >> 7) + from;
        result |= static_cast<uint32_t>(value < 0 ? 0 : value > 255 ? 255 : value) << shift;
    }
    return result;
}

// A frame draws what the one before it asked for.
static void RunFrames(int count) {
    for (int i = 0; i < count; i++) {
        Game_RunFrame();
    }
}

static void TestFade() {
    constexpr uint32_t kBack = 0x6080A0;
    D_007474A0.bgColor = kBack;
    D_007474A0.frameShift = 0;
    RunFrames(2);
    CHECK(IsAll(kDrawn, kBack) && classFADE_status(&D_00747470) == 0);

    // To black in 5 frames. The opacity of 0, 0x33, 0x66 and so on goes past 0x80, where it's black already.
    classFADE_start(&D_00747470, 0, 2 | 8, 0, 0, 0xFF000000, 5);
    const uint32_t expected[] = {0x6080A0, 0x394D60, 0x131A20, 0, 0, 0, 0};
    Game_RunFrame();
    for (int i = 0; i < 7; i++) {
        CHECK(classFADE_status(&D_00747470) == (i < 5 ? 1 | 2 | 8 : 1 | 2 | 4 | 8));
        Game_RunFrame();
        CHECK(IsAll(kDrawn, expected[i]));
        CHECK(Mix(kBack, static_cast<uint32_t>(i < 5 ? i * 0x33 : 0xFF) << 24) == expected[i]);
    }

    // Back, which ends by itself. Halfway between two colours, both the colour and the opacity change.
    classFADE_start(&D_00747470, 0, 8, 0, 0x80102030, 0x00302010, 4);
    int left = 4;
    Game_RunFrame();
    for (const uint32_t colour : {0x80102030u, 0x60182028u, 0x40202020u, 0x20282018u, 0x00302010u}) {
        CHECK(classFADE_status(&D_00747470) == (left-- > 0 ? 1 | 8 : 0));
        Game_RunFrame();
        CHECK(IsAll(kDrawn, Mix(kBack, colour)));
    }
    CHECK(classFADE_status(&D_00747470) == 0);
    Game_RunFrame();
    CHECK(IsAll(kDrawn, kBack));

    // The other two kinds add the colour to the picture, or take it away.
    classFADE_start(&D_00747470, 0, 2 | 8, 1, 0x80304050, 0x80304050, 1);
    RunFrames(2);
    CHECK(IsAll(kDrawn, 0x90C0F0));
    classFADE_start(&D_00747470, 0, 2 | 8, 2, 0x8090A010, 0x8090A010, 1);
    RunFrames(2);
    CHECK(IsAll(kDrawn, 0x000090));

    // One flag hides a fade without ending it.
    D_007474A0.flags5E0 |= 0x80000000u >> 14;
    RunFrames(2);
    CHECK(IsAll(kDrawn, kBack) && classFADE_status(&D_00747470) != 0);
    D_007474A0.flags5E0 &= ~(0x80000000u >> 14);
    RunFrames(2);
    CHECK(IsAll(kDrawn, 0x000090));
    classFADE_kill(&D_00747470);
    RunFrames(2);
    CHECK(IsAll(kDrawn, kBack) && classFADE_status(&D_00747470) == 0);

    // At 60 frames a second, a fade takes twice as many.
    D_007474A0.frameShift = 1;
    classFADE_start(&D_00747470, 0, 8, 0, 0, 0x80000000, 3);
    int frames = 0;
    while (classFADE_status(&D_00747470) != 0 && frames < 20) {
        Game_RunFrame();
        frames++;
    }
    Game_RunFrame();
    CHECK(frames == 7 && IsAll(kDrawn, 0));
    D_007474A0.frameShift = 0;
}

// The fades that the program can repeat go to black and back.
static void TestRepeat() {
    std::vector<uint32_t> colours;
    // One corner of the picture is enough here.
    D_003C1180 = 64;
    D_003C118C = 32;
    Game_RepeatFades(true);
    RunFrames(2);
    for (int i = 0; i < 100; i++) {
        Game_RunFrame();
        const uint32_t colour = Ps2Host::ReadPixel({kDrawn.address, 1, kDrawn.format}, 20, 20) & 0xFFFFFF;
        if (colours.empty() || colours.back() != colour) {
            colours.push_back(colour);
        }
    }
    const uint32_t back = 0x905030;
    int blacks = 0, backs = 0;
    for (const uint32_t colour : colours) {
        blacks += colour == 0;
        backs += colour == back;
    }
    CHECK(blacks == 2 && backs >= 2);
    Game_RepeatFades(false);
    D_003C1180 = kWidth;
    D_003C118C = kHeight;
    RunFrames(3);
    CHECK(IsAll(kDrawn, back));

    // What the window shows is that colour too, up to the rounding of the three layers.
    Game_RunFrame();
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
    TestSignals();
    TestImages();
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
    TestRegisters();
    TestCopy();
    TestFade();
    TestRepeat();
    Game_Stop();
    Ps2Host::CloseWindow();
    Copy::CloseGame();
    return Finish();
}
