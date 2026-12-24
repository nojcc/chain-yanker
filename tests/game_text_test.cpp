// Checks the debug text of a small made-up game, from the function that prints it to
// the picture in video memory, before it's copied to the buffer that's shown.
#include <string>
#include <vector>

#include <SDL3/SDL_main.h>

#include "copy/copy.h"
#include "game/draw.h"
#include "game/game.h"
#include "game/text.h"
#include "graphics/memory.h"
#include "made_up_game.h"
#include "ps2host/time.h"
#include "ps2host/video.h"

#include "game/decomp.h"

extern "C" {
#include "game/data.h"
#include "godhand/fileBuf.h"
}

constexpr int kWidth = 512, kHeight = 448;

// The number of the colour at a place in the font, which has 32 characters in a row,
// starting with a space. Each pixel depends on its character and its place in it.
static int FontPixel(int character, int x, int y) {
    return (character * 7 + x + y * 3) % 16;
}

// Colours 0 to 7 are transparent.
static uint32_t FontColor(int i) {
    return static_cast<uint32_t>(0x20 + i * 9) | static_cast<uint32_t>(0xF0 - i * 5) << 8 |
           static_cast<uint32_t>(i * 13) << 16 | (i >= 8 ? 0x80000000u : 0);
}

static Bytes MakeFont() {
    Bytes pixels, palette(64);
    for (int y = 0; y < 24; y++) {
        for (int x = 0; x < 256; x += 2) {
            const int character = ' ' + y / 8 * 32 + x / 8;
            pixels.push_back(static_cast<unsigned char>(FontPixel(character, x % 8, y % 8) |
                                                        FontPixel(character, x % 8 + 1, y % 8) << 4));
        }
    }
    for (int i = 0; i < 16; i++) {
        Put32(&palette, static_cast<size_t>(i) * 4, FontColor(i));
    }
    Bytes font = MakeImage(4, 256, 24, pixels, palette);
    // The size of the texture in the picture's own copy of the register: 256 by 32.
    Put32(&font, 0x28, 8u << 26 | 1u << 30);
    Put32(&font, 0x2C, 1);
    return font;
}

static uint32_t Screen(int x, int y) {
    return Ps2Host::ReadPixel({DRAWN_PICTURE * 32, kWidth / 64, Ps2Host::kColour32}, x, y) & 0xFFFFFF;
}

static uint32_t Modulate(uint32_t a, uint32_t b) {
    uint32_t result = 0;
    for (int shift = 0; shift < 24; shift += 8) {
        const uint32_t part = (a >> shift & 0xFF) * (b >> shift & 0xFF) / 128;
        result |= (part > 255 ? 255 : part) << shift;
    }
    return result;
}

// Whether the screen has this text there. A colour of 8 or more leaves out the
// transparent pixels, which are black then.
static bool Shows(const std::string& text, int x, int y, int color) {
    for (size_t i = 0; i < text.size(); i++) {
        for (int pixel = 0; pixel < 64; pixel++) {
            const int column = pixel % 8, row = pixel / 8;
            const int number = FontPixel(static_cast<unsigned char>(text[i]), column, row);
            uint32_t expected = Modulate(FontColor(number), TextColors()[static_cast<size_t>(color % 8)]);
            if (text[i] == ' ' || (color >= 8 && number < 8)) {
                expected = 0;
            }
            if (Screen(x + static_cast<int>(i) * 8 + column, y + row) != expected) {
                return false;
            }
        }
    }
    return true;
}

static bool IsBlack(int left, int top, int right, int bottom) {
    for (int y = top; y < bottom; y++) {
        for (int x = left; x < right; x++) {
            if (Screen(x, y) != 0) {
                return false;
            }
        }
    }
    return true;
}

static void TestHidden() {
    for (int i = 0; i < 3; i++) {
        printf_2E0DA8(40, 200, 0, 0, "Hidden");
        Game_RunFrame();
        CHECK(IsBlack(0, 0, kWidth, kHeight));
    }
}

static void TestShown() {
    Game_ShowDebugText(true);
    Game_RunFrame(); // these figures come from memory that nothing has set
    printf_2E0DA8(40, 200, 2, 0, "Up %d %s %04X", -12, "to", 0xAB);
    printf_2E0DA8(41, 217, 11, 0, "clear");
    Game_RunFrame();
    CHECK(Shows("Up -12 to 00AB", 40, 200, 2));
    CHECK(Shows("clear", 41, 217, 11));
    CHECK(IsBlack(0, 200, 40, 208) && IsBlack(152, 200, kWidth, 208) && IsBlack(0, 208, kWidth, 217));

    // What the loop prints itself, in the formats that the made-up program has.
    CHECK(Shows("ab0,450", 80, 88, 0));
    CHECK(Shows("0-0-0-320", 80, 96, 0));
    CHECK(Shows("c2800,1C20", 80, 112, 0));
    CHECK(Shows("d2800,1C20", 80, 120, 0));
    CHECK(Shows("e2800,1C20", 80, 128, 0));

    // The next picture starts out black. Each of the two sets of packets is empty again.
    for (int i = 0; i < 3; i++) {
        Game_RunFrame();
        CHECK(IsBlack(0, 136, kWidth, kHeight) && Shows("ab0,450", 80, 88, 0));
    }
}

static void TestEdges() {
    // Two whole characters fit on the right, and nothing past it or too far down.
    printf_2E0DA8(496, 300, 1, 0, "abcdef");
    printf_2E0DA8(512, 310, 1, 0, "abcdef");
    printf_2E0DA8(0, -9, 1, 0, "abcdef");
    printf_2E0DA8(8, 444, 1, 0, "abc");
    Game_RunFrame();
    CHECK(Shows("ab", 496, 300, 1) && IsBlack(0, 308, kWidth, 444) && IsBlack(0, 0, kWidth, 8));
    CHECK(!IsBlack(8, 444, 32, 448) && IsBlack(32, 444, kWidth, 448));

    // A new line starts on the left, 8 lines below the last one that did.
    D_0061B280.curY = 300;
    printf_2E0DA8(100, 290, 1, 0, "one\ntwo\nfour");
    Game_RunFrame();
    CHECK(Shows("one", 100, 290, 1) && Shows("two", 0, 308, 1) && Shows("four", 0, 316, 1));

    // Longer text than the buffer is cut off.
    const std::string text(2000, 'x');
    printf_2E0DA8(0, 400, 1, 0, "%s", text.c_str());
    Game_RunFrame();
    CHECK(Shows(std::string(64, 'x'), 0, 400, 1));

    // Another size of character: twice as wide.
    Moji_size_set(16, 8);
    printf_2E0DA8(0, 400, 1, 0, "Q");
    Moji_size_set(0, 0);
    Game_RunFrame();
    for (int x = 0; x < 16; x++) {
        CHECK(Screen(x, 400) == Modulate(FontColor(FontPixel('Q', x / 2, 0)), TextColors()[1]));
    }
    CHECK(IsBlack(16, 400, kWidth, 408));
}

// A frame draws 2,049 characters, and the next one starts to count again.
static void TestLimit() {
    const std::string line(64, 'm');
    for (int frame = 0; frame < 3; frame++) {
        for (int i = 0; i < 33; i++) {
            printf_2E0DA8(0, 140 + i * 9, 3, 0, "%s", line.c_str());
        }
        Game_RunFrame();
        CHECK(Shows(line, 0, 140, 3) || frame == 0);
        // The loop has printed its own five lines before this one's.
        CHECK(!Shows(line, 0, 140 + 32 * 9, 3));
    }
}

static void TestWindow() {
    Game_RunFrame(); // the picture before this one is shown while it's drawn
    CHECK(Ps2Host::UpdateWindow());
    const std::string path = (sFolder / "window.png").string();
    CHECK(Ps2Host::SaveWindowImage(path.c_str()));
    SDL_Surface* window = SDL_LoadPNG(path.c_str());
    CHECK(window != nullptr && window->w == 960 && window->h == 720);
    int bright = 0;
    for (int x = 0; window != nullptr && x < window->w; x++) {
        Uint8 r = 0, g = 0, b = 0;
        SDL_ReadSurfacePixel(window, x, 144 * 720 / kHeight, &r, &g, &b, nullptr);
        bright += r + g + b > 60;
    }
    CHECK(bright > 480);
    SDL_DestroySurface(window);
}

static void TestDamaged() {
    alignas(16) static unsigned char file[0x1000];
    Ps2_AddMemory(file, sizeof(file));
    const Bytes good = MakeFont();
    const auto loads = [&](const Bytes& data, size_t size) {
        std::memcpy(file, data.data(), data.size());
        return Game_LoadTexture(file, static_cast<unsigned int>(size), FONT_IMAGE, FONT_PALETTE) != 0;
    };
    CHECK(loads(good, good.size()));
    for (const size_t size : {size_t{0}, size_t{15}, size_t{40}, good.size() - 1}) {
        CHECK(!loads(good, size));
    }
    for (const auto& [offset, value] : std::vector<std::pair<size_t, unsigned char>>{
             {0, 'X'}, {0x18, 1}, {0x19, 0xFF}, {0x1C, 0x31}, {0x23, 3}, {0x25, 0x20}, {0x26, 0}}) {
        Bytes damaged = good;
        damaged[offset] = value;
        CHECK(!loads(damaged, good.size()));
    }
}

// A program whose text would make printf read something that isn't there.
static void TestFormats() {
    for (const char* format : {"%s,%d", "%d", "%d,%d,%d", "%d,%", "%d,%*d", "%d,%ld", "%d,%n"}) {
        Save("SLUS_215.03", MakeGameProgram({{0x0041ECC0, Text(format)}}));
        std::string error;
        CHECK(Copy::OpenGame(sFolder.string(), &error));
        CHECK(!Game_LoadData());
        Copy::CloseGame();
    }
}

int main(int, char**) {
    Ps2Host::SkipWaits(true);
    Ps2Host::RunHeadless();
    MakeFolder();
    const Bytes font = MakeFont();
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
    TestHidden();
    TestShown();
    TestEdges();
    TestLimit();
    TestWindow();
    TestDamaged();
    Game_Stop();
    Ps2Host::CloseWindow();
    Copy::CloseGame();
    TestFormats();
    return Finish();
}
