// Checks the title screen of a small made-up game: its logos, the title, the menu, the
// choice of a level, and what comes after them. Every picture is one colour.
//
// With "same", it compares every frame that a graphics card and the processor draw instead,
// in the full size and with pictures that have more in them.
#include <algorithm>
#include <cmath>
#include <functional>
#include <string>
#include <vector>

#include <SDL3/SDL_main.h>

#include "copy/copy.h"
#include "game/draw.h"
#include "game/game.h"
#include "game/title.h"
#include "graphics/graphics_card.h"
#include "graphics/memory.h"
#include "graphics/renderer.h"
#include "made_up_game.h"
#include "ps2host/input.h"
#include "ps2host/time.h"
#include "ps2host/video.h"
#include "tests/test_device.h"
#include "tests/virtual_gamepad.h"

#include "game/decomp.h"

extern "C" {
#include "godhand/cIDBase.h"
#include "godhand/cIDBaseAnim.h"
#include "godhand/gameWork.h"
extern unsigned int D_003C11AC;                // where textures start
extern int D_003C1180, D_003C118C, D_00586B80; // the size of the screen, and its top line
void func_002ABDC0(cIDBaseObj* self, cIDBaseEnt* ent);
int func_002AC6E0(cIDBaseObj* self, float t, float* x, float* y, cIDBaseEnt* ent);
int func_002AC878(cIDBaseObj* self, float t, float* x, float* y, cIDBaseEnt* ent);
}

constexpr int kWidth = 512;
// Drawing only this corner of the picture is quicker, and everything here is in it.
constexpr int kCornerWidth = 128, kCornerHeight = 64;
constexpr int kMiddle = 64;
constexpr const char* kLayout = "opening";
constexpr int kPictures = 9; // textures 0 to 8

static SDL_Joystick* sGamepad;

static uint32_t Float(float value) {
    uint32_t bits;
    std::memcpy(&bits, &value, 4);
    return bits;
}

static void Append(Bytes* data, const Bytes& more) {
    data->insert(data->end(), more.begin(), more.end());
}

// The colour of a texture. No part is above 0x80, so that opacity 0x80 leaves it as it is.
static uint32_t ColorOf(int texture) {
    return static_cast<uint32_t>(0x10 + texture * 12) | static_cast<uint32_t>(0x78 - texture * 9) << 8 |
           static_cast<uint32_t>(texture % 3 * 0x30 + 8) << 16;
}

// One transfer to video memory: the registers for it, then the pixels.
static Bytes MakeUpload(uint32_t format, uint32_t bufferWidth, uint32_t width, uint32_t height, const Bytes& pixels) {
    const uint32_t units = static_cast<uint32_t>(pixels.size() / 16);
    Bytes data = Words({4,
                        0x10000000,
                        0xE,
                        0, // four registers
                        0,
                        bufferWidth << 16 | format << 24,
                        0x50,
                        0, // BITBLTBUF
                        0,
                        0,
                        0x51,
                        0, // TRXPOS
                        width,
                        height,
                        0x52,
                        0, // TRXREG
                        0,
                        0,
                        0x53,
                        0, // TRXDIR
                        units | 0x8000,
                        0x08000000,
                        0,
                        0}); // pixels
    Append(&data, pixels);
    return data;
}

static bool sHasPatterns;

// The compiler's run-time checks make drawing on the processor many times slower.
#if defined(__has_feature)
#if __has_feature(address_sanitizer) || __has_feature(thread_sanitizer)
constexpr bool kIsChecked = true;
#else
constexpr bool kIsChecked = false;
#endif
#else
constexpr bool kIsChecked = false;
#endif

// A texture of 64 by 64 pixels with 256 colours, all of them the same pixel. With patterns, it
// has them all, in all kinds of opacity.
static Bytes MakeTexture(int number) {
    Bytes pixels(64 * 64, 5), colors(1024);
    Put32(&colors, 5 * 4, ColorOf(number) | 0x80000000);
    if (sHasPatterns) {
        for (size_t i = 0; i < pixels.size(); i++) {
            pixels[i] = static_cast<unsigned char>(i * 7 + i / 64 * static_cast<size_t>(number + 3) + (i & i / 64));
        }
        for (uint32_t i = 0; i < 256; i++) {
            Put32(&colors, i * 4, ColorOf(number) + i * 0x010203 + (i * 5 % 0x81) * 0x1000000);
        }
    }
    const Bytes image = MakeUpload(0x13, 1, 64, 64, pixels);
    const Bytes palette = MakeUpload(0, 1, 16, 16, colors);
    const uint32_t cluts = static_cast<uint32_t>(0x40 + image.size());
    const uint64_t tex0 = 1ull << 14 | 0x13ull << 20 | 6ull << 26 | 6ull << 30 | 1ull << 34 | 1ull << 61;
    Bytes data = Words({1, 0, 0x30, cluts, 1 | 1 << 16, 0, 0, 0, static_cast<uint32_t>(tex0),
                        static_cast<uint32_t>(tex0 >> 32), 0, 0, 0, 0x10, 0, 0});
    Append(&data, image);
    Append(&data, Words({0, 0x10, 0, 0}));
    Append(&data, palette);
    return data;
}

// Files with a number each, one after the other.
static Bytes MakePack(const std::vector<Bytes>& files, const std::string& tag) {
    const size_t start = (4 + files.size() * 8 + 15) / 16 * 16;
    Bytes data(start);
    Put32(&data, 0, static_cast<uint32_t>(files.size()));
    for (size_t i = 0; i < files.size(); i++) {
        Put32(&data, 4 + i * 4, static_cast<uint32_t>(data.size()));
        std::memcpy(&data[4 + files.size() * 4 + i * 4], tag.c_str(), std::min<size_t>(tag.size(), 3));
        Append(&data, files[i]);
    }
    return data;
}

struct Picture {
    int id;
    int family; // the id of the one it hangs off, or -1
    int texture;
    float x, y, width, height;
};

constexpr float kMenuY = 40, kLevelY = 54;
constexpr float kItemWidth = 12;

// The first one of a family isn't drawn. The others are placed from where it is.
static std::vector<Picture> MakePictures() {
    std::vector<Picture> pictures = {
        {17, -1, 0, 64, 32, 140, 80}, {16, -1, 6, 64, 32, 140, 80}, // the logos
        {0, -1, 2, 0, 0, 6, 6},       {1, -1, 2, 0, 0, 6, 6},       {2, -1, 2, 0, 0, 6, 6},    {48, -1, 2, 0, 0, 6, 6},
        {20, 0, 1, 64, 32, 140, 80}, // the title
        {21, 1, 2, 10, 10, 6, 6},     {22, 2, 2, 20, 10, 6, 6},     {23, 48, 2, 30, 10, 6, 6}, {3, 1, 3, 10, 20, 6, 6},
        {4, 1, 3, 20, 20, 6, 6},      {5, 1, 3, 30, 20, 6, 6},      {6, 0, 4, 40, 20, 6, 6},   {7, 0, 4, 50, 20, 6, 6},
        {8, 0, 4, 60, 20, 6, 6},      {10, 0, 5, 70, 20, 6, 6},
    };
    for (int id = 49; id <= 57; id++) {
        pictures.push_back({id, 48, 3 + (id - 49) / 3, 0, kMenuY, kItemWidth, 6});
    }
    for (int id = 32; id <= 40; id++) {
        pictures.push_back({id, 2, 3 + (id - 32) / 3, 0, kLevelY, kItemWidth, 6});
    }
    for (int id = 11; id <= 13; id++) {
        pictures.push_back({id, 2, 8, 0, kLevelY, kItemWidth, 6});
    }
    return pictures;
}

static Bytes MakeLayout() {
    const std::vector<Picture> pictures = MakePictures();
    Bytes layout = Text("IDP");
    Append(&layout, Words({static_cast<uint32_t>(pictures.size()), 0, 0}));
    for (size_t i = 0; i < pictures.size(); i++) {
        const Picture& picture = pictures[i];
        int parent = 0xFF;
        for (size_t j = 0; j < pictures.size(); j++) {
            if (picture.family >= 0 && pictures[j].id == picture.family) {
                parent = static_cast<int>(j) + 1;
            }
        }
        Bytes record(0x2E0);
        record[1] = static_cast<unsigned char>(i + 1);
        record[2] = static_cast<unsigned char>(parent);
        record[3] = static_cast<unsigned char>(picture.id);
        const bool isFirst = picture.id <= 2 || picture.id == 48;
        Put32(&record, 0x04, isFirst ? 0x88000000 : 0x80000000);
        Put32(&record, 0x08, Float(picture.x));
        Put32(&record, 0x0C, Float(picture.y));
        Put32(&record, 0x14, Float(picture.width));
        Put32(&record, 0x18, Float(picture.height));
        Put32(&record, 0x28, Float(1));
        Put32(&record, 0x2C, Float(1));
        Put32(&record, 0x48, Float(1));
        Put32(&record, 0x4C, Float(1));
        Put32(&record, 0x50, 0x80808080);
        record[0x55] = 2; // the title's textures
        record[0x56] = static_cast<unsigned char>(picture.texture);
        record[0x58] = 6;
        record[0x5A] = 5;                              // where in the frame it is drawn
        record[0x59] = picture.width > 100 ? 0xFF : 0; // layer -1 is behind 0
        Put32(&record, 0x60, Float(1));
        record[0x66] = 0;
        Append(&layout, record);
    }
    std::vector<Bytes> textures;
    for (int i = 0; i < kPictures; i++) {
        textures.push_back(MakeTexture(i));
    }
    return MakePack({MakePack({layout}, "IDP"), MakePack(textures, "TEX")}, kLayoutTag);
}

// Where an item is when one is selected: that one is in the middle and wider.
static float ItemX(int item, int selected, float distance) {
    const int place = (item - selected + 3) % 3;
    return static_cast<float>(kMiddle) + (place == 0 ? 0 : place == 1 ? distance : -distance);
}

static Bytes MakeModule() {
    Bytes data(20000);
    std::memcpy(&data[15008], kLayout, std::strlen(kLayout));
    for (int item = 0; item < 3; item++) {
        for (int selected = 0; selected < 3; selected++) {
            const size_t at = static_cast<size_t>(item * 3 + selected) * 4;
            Put32(&data, 15472 + at, static_cast<uint32_t>(ItemX(item, selected, 40)));
            Put32(&data, 15512 + at, Float(item == selected ? 1.5f : 1));
            Put32(&data, 15552 + at, static_cast<uint32_t>(ItemX(item, selected, 30)));
            Put32(&data, 15592 + at, Float(item == selected ? 2 : 1));
        }
    }
    return data;
}

static bool WriteGame(const Bytes& module, const Bytes& layout, int language) {
    const Bytes font = MakeImage(4, 256, 24, Bytes(256 * 24 / 2), Bytes(64));
    const std::vector<std::pair<std::string, Bytes>> files = {
        {StartupFile(2), Pattern(300, 1)},      {StartupFile(4), Bytes(400)},
        {StartupFile(1), Pattern(500, 3)},      {ObjectFile(0x100), Pattern(600, 4)},
        {ObjectFile(kObject), Pattern(700, 5)}, {kFont, font},
        {"dll/debugoptimize/r020.rel", module}, {LayoutFile(kLayout, language), layout},
    };
    std::vector<std::pair<std::string, uint32_t>> list;
    std::vector<Bytes> contents;
    for (const auto& [name, data] : files) {
        list.push_back({name, static_cast<uint32_t>(data.size())});
        contents.push_back(data);
    }
    Save("_DATA.AFS", MakeAfs(contents));
    Save("GODHAND.FST", MakeListOf(list));
    Save("SLUS_215.03", MakeGameProgram());
    std::string error;
    return Copy::OpenGame(sFolder.string(), &error);
}

static uint32_t Screen(int x, int y) {
    return Ps2Host::ReadPixel({DRAWN_PICTURE * 32, kCornerWidth / 64, Ps2Host::kColour32}, x, y) & 0xFFFFFF;
}

// Whether there's a picture with this texture here, whatever its opacity is, in front of
// the title.
static bool IsItem(int x, float y, int texture) {
    const uint32_t color = Screen(x, static_cast<int>(y));
    for (int shift = 0; shift < 24; shift += 8) {
        const int behind = static_cast<int>(ColorOf(1) >> shift & 0xFF);
        const int front = static_cast<int>(ColorOf(texture) >> shift & 0xFF);
        const int part = static_cast<int>(color >> shift & 0xFF);
        if (part < std::min(behind, front) - 2 || part > std::max(behind, front)) {
            return false;
        }
    }
    return color != ColorOf(1);
}

static void RunFrames(int count) {
    for (int i = 0; i < count; i++) {
        Ps2Host::UpdateWindow();
        Game_RunFrame();
    }
}

static bool RunUntil(const std::function<bool()>& isDone, int most) {
    for (int i = 0; i < most && !isDone(); i++) {
        RunFrames(1);
    }
    return isDone();
}

static bool IsAt(int step, int part) {
    return Game_Title.state == TITLE_TITLE && Game_Title.step == step && Game_Title.part == part;
}

static void Press(SDL_GamepadButton button) {
    SDL_SetJoystickVirtualButton(sGamepad, button, true);
    RunFrames(2);
    SDL_SetJoystickVirtualButton(sGamepad, button, false);
    RunFrames(2);
}

// The buttons that set some bits, in the made-up table. Any of these does what the bits
// ask for, and none of the others.
struct Buttons {
    SDL_GamepadButton confirm, cancel, previous, next;
};
static Buttons sButtons;

static bool FindButtons() {
    const SDL_GamepadButton buttons[] = {
        SDL_GAMEPAD_BUTTON_BACK,          SDL_GAMEPAD_BUTTON_START,          SDL_GAMEPAD_BUTTON_DPAD_UP,
        SDL_GAMEPAD_BUTTON_DPAD_RIGHT,    SDL_GAMEPAD_BUTTON_DPAD_DOWN,      SDL_GAMEPAD_BUTTON_DPAD_LEFT,
        SDL_GAMEPAD_BUTTON_LEFT_SHOULDER, SDL_GAMEPAD_BUTTON_RIGHT_SHOULDER, SDL_GAMEPAD_BUTTON_NORTH,
        SDL_GAMEPAD_BUTTON_EAST,          SDL_GAMEPAD_BUTTON_SOUTH,          SDL_GAMEPAD_BUTTON_WEST,
        SDL_GAMEPAD_BUTTON_LEFT_STICK,    SDL_GAMEPAD_BUTTON_RIGHT_STICK,
    };
    const unsigned long long bits[] = {0x8010000000, 0x20000000, 0x8000000, 0x4000000};
    SDL_GamepadButton* const results[] = {&sButtons.confirm, &sButtons.cancel, &sButtons.previous, &sButtons.next};
    int found = 0;
    for (const SDL_GamepadButton button : buttons) {
        // Each button on its own: press it and see what the game makes of it.
        SDL_SetJoystickVirtualButton(sGamepad, button, true);
        RunFrames(1);
        long long pressed;
        std::memcpy(&pressed, &D_007474A0.trg, sizeof(pressed));
        SDL_SetJoystickVirtualButton(sGamepad, button, false);
        RunFrames(2);
        int which = -1, count = 0;
        for (int i = 0; i < 4; i++) {
            if (static_cast<unsigned long long>(pressed) & bits[i]) {
                which = i;
                count++;
            }
        }
        if (count == 1) {
            *results[which] = button;
            found |= 1 << which;
        }
    }
    return found == 15;
}

// Each logo fades in, stays and fades out, and a button cuts it short.
static void TestLogos() {
    CHECK(RunUntil([] { return Game_Title.state == TITLE_LOGOS && Game_Title.step == 12; }, 60));
    RunFrames(2);
    CHECK(Screen(100, 10) == ColorOf(0));
    const auto framesIn = [](int step) {
        int frames = 0;
        while (Game_Title.state == TITLE_LOGOS && Game_Title.step == step && frames < 200) {
            RunFrames(1);
            frames++;
        }
        return frames;
    };
    CHECK(std::abs(framesIn(12) - 59) <= 1);
    CHECK(framesIn(13) > 20);
    CHECK(RunUntil([] { return Game_Title.step == 32; }, 60));
    RunFrames(2);
    CHECK(Screen(100, 10) == ColorOf(6));
    Press(sButtons.confirm);
    CHECK(Game_Title.step == 33);
    CHECK(RunUntil([] { return Game_Title.step == 42; }, 60));
    RunFrames(2);
    CHECK(Screen(100, 10) == ColorOf(7));
    CHECK(RunUntil([] { return IsAt(STEP_PRESS_START, 1); }, 120));
}

static void TestPressStart() {
    RunFrames(20);
    CHECK(Screen(100, 10) == ColorOf(1));
    CHECK(Screen(10, 10) == ColorOf(2) && Screen(20, 10) == ColorOf(1) && Screen(30, 10) == ColorOf(1));
    // One picture glows, and the ones for after a button aren't there yet.
    CHECK(Screen(10, 20) == ColorOf(1) && Screen(20, 20) == ColorOf(1) && Screen(50, 20) == ColorOf(1));
    std::vector<uint32_t> colors;
    for (int i = 0; i < 60; i++) {
        RunFrames(1);
        const uint32_t color = Screen(30, 20);
        if (colors.empty() || colors.back() != color) {
            colors.push_back(color);
        }
    }
    CHECK(colors.size() > 10);
    Press(sButtons.confirm);
    CHECK(RunUntil([] { return IsAt(STEP_MENU, 1); }, 40));
    RunFrames(2);
    CHECK(Screen(10, 10) == ColorOf(1) && Screen(30, 10) == ColorOf(2));
}

// A picture can be placed by its middle or by any corner, and turned around that place.
static void TestPlaces() {
    cIDBaseEnt* entry = cIDBase_getIDWork(&Game_Title.layout, 23);
    entry->posX = 80;
    entry->posY = 20;
    entry->f68 = 16;
    entry->f6C = 8;
    // How far the picture goes from there: left, right, up and down.
    const int reach[5][4] = {{8, 8, 4, 4}, {0, 16, 0, 8}, {16, 0, 0, 8}, {0, 16, 8, 0}, {16, 0, 8, 0}};
    for (int align = 0; align < 5; align++) {
        entry->b89 = static_cast<unsigned char>(align);
        const auto& [left, right, up, down] = reach[align];
        for (const bool isTurned : {false, true}) {
            // A quarter turn takes right to down, and down to left.
            entry->rotSpeed = isTurned ? 1.5707964f : 0;
            RunFrames(2);
            const int west = isTurned ? down : left, east = isTurned ? up : right;
            const int north = isTurned ? left : up, south = isTurned ? right : down;
            // The game draws everything one pixel to the right and down.
            for (int y = -20; y < 20; y++) {
                for (int x = -20; x < 20; x++) {
                    const bool isEdge = x == -west || x == east || y == -north || y == south;
                    const bool isInside = x > -west && x < east && y > -north && y < south;
                    if (!isEdge && (Screen(81 + x, 21 + y) == ColorOf(2)) != isInside) {
                        CHECK(!"the picture is where it should be");
                        x = y = 20;
                    }
                }
            }
        }
    }
    entry->b89 = 0;
    entry->rotSpeed = 0;
}

static void TestMenu() {
    CHECK(Game_Title.mode == MENU_START);
    // The selected one is one and a half times as wide.
    CHECK(IsItem(kMiddle, kMenuY, 3) && IsItem(kMiddle + 8, kMenuY, 3) && !IsItem(kMiddle + 12, kMenuY, 3));
    CHECK(IsItem(kMiddle + 40, kMenuY, 4) && IsItem(kMiddle + 45, kMenuY, 4) && !IsItem(kMiddle + 49, kMenuY, 4));
    CHECK(IsItem(kMiddle - 40, kMenuY, 5));

    // Its colour gets stronger and weaker, and the others stay faint.
    uint32_t least = 0xFFFFFF, most = 0;
    for (int i = 0; i < 60; i++) {
        RunFrames(1);
        const uint32_t part = Screen(kMiddle, static_cast<int>(kMenuY)) & 0xFF;
        least = std::min(least, part);
        most = std::max(most, part);
    }
    CHECK(most == (ColorOf(3) & 0xFF) || most == (ColorOf(3) & 0xFF) - 1);
    CHECK(least < most - 5);

    Press(sButtons.next);
    CHECK(Game_Title.mode == MENU_LOAD && RunUntil([] { return IsAt(STEP_MENU, 1); }, 20));
    Press(sButtons.next);
    CHECK(Game_Title.mode == MENU_OPTIONS && RunUntil([] { return IsAt(STEP_MENU, 1); }, 20));
    Press(sButtons.next);
    CHECK(Game_Title.mode == MENU_START && RunUntil([] { return IsAt(STEP_MENU, 1); }, 20));
    Press(sButtons.previous);
    CHECK(Game_Title.mode == MENU_OPTIONS && RunUntil([] { return IsAt(STEP_MENU, 1); }, 20));

    // Neither the options nor the screen to load a game exist, so the menu comes back.
    RunFrames(5);
    Press(sButtons.confirm);
    CHECK(Game_Title.part >= 30);
    CHECK(RunUntil([] { return IsAt(STEP_MENU, 1); }, 60));
    RunFrames(20);
    CHECK(Screen(100, 10) == ColorOf(1));
    Press(sButtons.previous);
    CHECK(Game_Title.mode == MENU_LOAD && RunUntil([] { return IsAt(STEP_MENU, 1); }, 20));
    RunFrames(5);
    Press(sButtons.confirm);
    CHECK(Game_Title.part >= 20);
    CHECK(RunUntil([] { return Game_Title.part == 24; }, 60));
    CHECK(RunUntil([] { return IsAt(STEP_MENU, 1); }, 60));
    RunFrames(2);
    CHECK(Screen(100, 10) == ColorOf(1));

    // Back to the title, and to the menu again
    Press(sButtons.cancel);
    CHECK(IsAt(STEP_PRESS_START, 1));
    Press(sButtons.confirm);
    CHECK(RunUntil([] { return IsAt(STEP_MENU, 1); }, 40));
    CHECK(Game_Title.mode == MENU_LOAD);
    Press(sButtons.previous);
    CHECK(RunUntil([] { return IsAt(STEP_MENU, 1) && Game_Title.mode == MENU_START; }, 20));
}

static void TestLevels() {
    RunFrames(5);
    Press(sButtons.confirm);
    CHECK(RunUntil([] { return IsAt(STEP_LEVEL, 1); }, 60));
    CHECK(Game_Title.level == 1);
    RunFrames(3);
    CHECK(IsItem(kMiddle, kLevelY, 4) && IsItem(kMiddle + 11, kLevelY, 4) && !IsItem(kMiddle + 15, kLevelY, 4));
    CHECK(Screen(kMiddle, static_cast<int>(kMenuY)) == ColorOf(1));

    // The last level is locked, so it can't be chosen.
    Press(sButtons.next);
    CHECK(Game_Title.level == 2 && RunUntil([] { return IsAt(STEP_LEVEL, 1); }, 20));
    RunFrames(5);
    Press(sButtons.confirm);
    CHECK(IsAt(STEP_LEVEL, 1));
    Press(sButtons.previous);
    CHECK(Game_Title.level == 1 && RunUntil([] { return IsAt(STEP_LEVEL, 1); }, 20));
    RunFrames(5);

    // Any other one fades to black. Then the title comes back.
    Press(sButtons.confirm);
    CHECK(RunUntil([] { return Game_Title.step == STEP_EXIT; }, 20));
    CHECK(RunUntil([] { return IsAt(STEP_EXIT, 3); }, 200));
    CHECK(RunUntil([] { return Game_Title.step != STEP_EXIT; }, 20));
    CHECK(RunUntil([] { return IsAt(STEP_PRESS_START, 1); }, 10));
    RunFrames(20);
    CHECK(Screen(100, 10) == ColorOf(1));
}

// A picture can show the parts of its texture one after the other, once or over and over.
static void TestCells() {
    cIDBaseObj layout{};
    cIDBaseSrc record{};
    cIDBaseEnt entry{};
    entry.src = &record;
    auto* cells = reinterpret_cast<cIDBaseSrcAnim*>(&record);
    cells->uvRate = 2; // frames for each
    cells->uvCols = 3;
    cells->uvRows = 2;
    const auto shown = [&] {
        CHECK(std::abs(entry.f70[2] - entry.f70[0] - 1.0f / 3) < 1e-6f && entry.f70[3] - entry.f70[1] == 0.5f);
        return static_cast<int>(std::lround(entry.f70[0] * 3)) + 3 * static_cast<int>(std::lround(entry.f70[1] * 2));
    };
    func_002ABDC0(&layout, &entry);
    CHECK(entry.f70[2] == 0); // the record doesn't ask for it
    cells->flags = 0x2000000;
    for (const int mode : {0, 2}) {
        cells->uvMode = static_cast<unsigned char>(mode);
        entry.flags = entry.jit[0] = 0;
        for (int frame = 0; frame < 12; frame++) {
            func_002ABDC0(&layout, &entry);
            CHECK(shown() == (mode == 0 ? frame / 2 : 5 - frame / 2));
            CHECK((entry.flags & 0x4000) == 0);
        }
        func_002ABDC0(&layout, &entry);
        CHECK((entry.flags & 0x4000) != 0);
    }
    cells->flags |= 0x100000;
    entry.flags = 0x20; // paused
    entry.jit[0] = 12;
    func_002ABDC0(&layout, &entry);
    CHECK((entry.flags & 0x4000) == 0 && entry.jit[0] == 12);
}

// A path goes from its second point to the last but one.
static void TestPaths() {
    cIDBaseObj layout{};
    cIDBaseSrc record{};
    cIDBaseEnt entry{};
    entry.src = &record;
    const float points[5][2] = {{-9, -9}, {10, 20}, {13, 24}, {13, 39}, {90, 90}}; // 5 long, then 15
    const float length = 20;
    std::memcpy(record.partA, points, sizeof(points));
    std::memcpy(entry.unk9C, &length, sizeof(length));
    entry.part[0] = record.partA;
    const short count = 5;
    std::memcpy(&record.unk67[7], &count, sizeof(count));
    const auto isAt = [&](float part, float x, float y) {
        float at[2] = {};
        return func_002AC878(&layout, part, &at[0], &at[1], &entry) && std::abs(at[0] - x) < 1e-4f &&
               std::abs(at[1] - y) < 1e-4f;
    };
    CHECK(isAt(0, 10, 20) && isAt(0.125f, 11.5f, 22) && isAt(0.25f, 13, 24) && isAt(0.5f, 13, 29) && isAt(1, 13, 39));
    float x = 7, y = 7;
    CHECK(!func_002AC878(&layout, 1.5f, &x, &y, &entry) && x == 7);
    // Every number in the made-up matrix for curves is a quarter.
    CHECK(func_002AC6E0(&layout, 0, &x, &y, &entry));
    CHECK(std::abs(x - (-9 + 10 + 13 + 13) / 4.0f) < 1e-4f && std::abs(y - (-9 + 20 + 24 + 39) / 4.0f) < 1e-4f);
    const short tooFew = 3;
    std::memcpy(&record.unk67[7], &tooFew, sizeof(tooFew));
    CHECK(!func_002AC878(&layout, 0, &x, &y, &entry) && !func_002AC6E0(&layout, 0, &x, &y, &entry));
}

// Files that can't be a title screen leave the game waiting without one.
static void TestBadFiles() {
    Bytes module = MakeModule();
    Put32(&module, 15472, 0x7FFFFFFF);
    const std::pair<Bytes, Bytes> games[] = {
        {module, MakeLayout()}, {Bytes(100), MakeLayout()}, {MakeModule(), Bytes(64)}};
    for (const auto& [badModule, layout] : games) {
        CHECK(WriteGame(badModule, layout, 0));
        CHECK(Game_Start());
        RunFrames(30);
        CHECK(Game_Title.state == TITLE_WAIT && Game_Title.layout.ent == nullptr);
        Game_Stop();
        Copy::CloseGame();
    }
}

// The contents of video memory after each frame of the logos, the title and the menu.
static std::vector<std::vector<uint8_t>> RecordFrames() {
    CHECK(WriteGame(MakeModule(), MakeLayout(), 0));
    CHECK(Game_Start());
    std::vector<std::vector<uint8_t>> frames;
    const auto record = [&](int count) {
        for (int i = 0; i < count; i++) {
            RunFrames(1);
            Ps2Host::FinishDrawing();
            // Without the textures, which are the same for both.
            const size_t end = static_cast<size_t>(D_003C11AC) * Ps2Host::kBlockSize;
            frames.emplace_back(Ps2Host::videoMemory, Ps2Host::videoMemory + end);
        }
    };
    const auto press = [&](SDL_GamepadButton button) {
        SDL_SetJoystickVirtualButton(sGamepad, button, true);
        record(2);
        SDL_SetJoystickVirtualButton(sGamepad, button, false);
        record(2);
    };
    if (kIsChecked) {
        D_003C1180 = kWidth / 2;
        D_003C118C = 0xE0;
        D_00586B80 = 0x800 - D_003C118C / 2;
    }
    CHECK(FindButtons());
    Game_Title.state = TITLE_LOGOS;
    Game_Title.step = Game_Title.part = 0;
    CHECK(RunUntil([] { return Game_Title.state == TITLE_LOGOS && Game_Title.step == 12; }, 60));
    record(10);
    for (int i = 0; i < 40 && Game_Title.state != TITLE_TITLE; i++) {
        press(sButtons.confirm);
    }
    CHECK(Game_Title.state == TITLE_TITLE);
    record(10);
    for (int i = 0; i < 10 && Game_Title.step != STEP_MENU; i++) {
        press(sButtons.confirm);
    }
    CHECK(Game_Title.step == STEP_MENU);
    record(20);
    Game_Stop();
    Copy::CloseGame();
    return frames;
}

static void TestSame() {
    SDL_SetHint(SDL_HINT_JOYSTICK_ALLOW_BACKGROUND_EVENTS, "1");
    SDL_GPUDevice* device = OpenTestDevice();
    CHECK(Ps2Host::OpenInput());
    sGamepad = AttachGamepad();
    ReleaseTriggers(sGamepad);
    sHasPatterns = true;
    const auto expected = RecordFrames();
    CHECK(expected.size() > 60 && expected.front() != expected.back());
    Ps2Host::SetRenderer(Ps2Host::MakeGraphicsCardRenderer(device, {SCALE_ONE, SCALE_ONE}));
    CHECK(Ps2Host::GetRenderer().GetScale().across == SCALE_ONE);
    const auto drawn = RecordFrames();
    CHECK(drawn.size() == expected.size());
    int differences = 0;
    for (size_t i = 0; i < std::min(drawn.size(), expected.size()); i++) {
        differences += drawn[i] != expected[i];
    }
    std::printf("%zu frames, of which %d differ\n", drawn.size(), differences);
    CHECK(differences == 0);
    Ps2Host::SetRenderer(nullptr);
    Ps2Host::CloseInput();
    SDL_DestroyGPUDevice(device);
}

int main(int argc, char** argv) {
    Ps2Host::SkipWaits(true);
    if (argc == 2 && std::string(argv[1]) == "same") {
        MakeFolder();
        TestSame();
        return Finish();
    }
    Ps2Host::RunHeadless();
    MakeFolder();
    CHECK(Ps2Host::OpenWindow("Test"));
    CHECK(Ps2Host::OpenInput());
    sGamepad = AttachGamepad();
    ReleaseTriggers(sGamepad);
    TestCells();
    TestBadFiles();
    // This layout is for the language that the game starts with.
    CHECK(WriteGame(MakeModule(), MakeLayout(), 0));
    CHECK(Game_Start());
    D_003C1180 = kCornerWidth;
    D_003C118C = kCornerHeight;
    D_00586B80 = 0x800 - kCornerHeight / 2;
    CHECK(FindButtons());
    // The buttons have cut the logos short, so this starts them again.
    Game_Title.state = TITLE_LOGOS;
    Game_Title.step = Game_Title.part = 0;
    TestPaths();
    TestLogos();
    TestPressStart();
    TestPlaces();
    TestMenu();
    TestLevels();
    Game_Stop();
    Copy::CloseGame();
    Ps2Host::CloseInput();
    Ps2Host::CloseWindow();
    return Finish();
}
