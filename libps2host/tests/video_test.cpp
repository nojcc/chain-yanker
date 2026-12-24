#include "ps2host/video.h"

#include <filesystem>
#include <string>
#include <vector>

#include <SDL3/SDL.h>

#include "test.h"

using namespace Ps2Host;

struct Picture {
    SDL_Surface* surface;

    // Red, green and blue as one number.
    unsigned Get(int x, int y) const {
        Uint8 r, g, b;
        CHECK(SDL_ReadSurfacePixel(surface, x, y, &r, &g, &b, nullptr));
        return static_cast<unsigned>(r << 16 | g << 8 | b);
    }
};

static Picture Window(int width = 960) {
    CHECK(UpdateWindow());
    const std::string path =
        (std::filesystem::temp_directory_path() / ("libps2host-" + std::to_string(SDL_GetTicksNS()) + ".png")).string();
    CHECK(SaveWindowImage(path.c_str()));
    SDL_Surface* surface = SDL_LoadPNG(path.c_str());
    std::filesystem::remove(path);
    CHECK(surface && surface->w == width && surface->h == 720);
    return {surface};
}

static void Open() {
    RunHeadless();
    CHECK(OpenWindow("Test"));
}

static void TestNone() {
    Open();
    const Picture picture = Window();
    CHECK(picture.Get(0, 0) == 0 && picture.Get(480, 360) == 0);
    CloseWindow();
}

static void TestScale() {
    Open();
    // SDL may be a pixel off where two colours meet, so this looks inside them.
    // 3 by 1 pixels: 320 times larger, from the left edge to the right one and 200 pixels from the top.
    const unsigned char pixels[] = {255, 0, 0, 255, 0, 255, 0, 255, 0, 0, 255, 255};
    ShowImage(pixels, 3, 1);
    Picture picture = Window();
    CHECK(picture.Get(0, 205) == 0xFF0000 && picture.Get(315, 515) == 0xFF0000);
    CHECK(picture.Get(325, 360) == 0x00FF00 && picture.Get(959, 360) == 0x0000FF);
    CHECK(picture.Get(480, 199) == 0 && picture.Get(480, 520) == 0);

    ShowImage(nullptr, 0, 0);
    picture = Window();
    CHECK(picture.Get(480, 360) == 0);
    CloseWindow();
}

static void TestShrink() {
    Open();
    const std::vector<unsigned char> white(1920 * 100 * 4, 255);
    ShowImage(white.data(), 1920, 100); // half as large, so 960 by 50
    const Picture picture = Window();
    CHECK(picture.Get(0, 360) == 0xFFFFFF && picture.Get(959, 360) == 0xFFFFFF);
    CHECK(picture.Get(480, 330) == 0 && picture.Get(480, 390) == 0);
    CloseWindow();
}

static void TestOpacity() {
    Open();
    const unsigned char pixels[] = {200, 100, 50, 0, 200, 100, 50, 255};
    ShowImage(pixels, 2, 1);
    const Picture picture = Window();
    CHECK(picture.Get(200, 360) == 0 && picture.Get(700, 360) == 0xC86432);
    CloseWindow();
}

// The window has the shape of the picture, and so has a television picture in a window of another shape.
static void TestShape() {
    for (const VideoSettings& wrong : {VideoSettings{true, 0, 4, 3},
                                       {true, 5, 4, 3},
                                       {true, 1, 1, 1},
                                       {true, 1, 5, 1},
                                       {true, 1, 0, 0},
                                       {true, 1, -16, -9}}) {
        CHECK(!SetVideo(wrong));
    }
    CHECK(SetVideo({true, 4, 16, 9}));
    Open();
    const unsigned char pixels[] = {255, 0, 0, 255, 0, 255, 0, 255};
    ShowScreen(pixels, 2, 1);
    const Picture picture = Window(1280);
    CHECK(picture.Get(5, 5) == 0xFF0000 && picture.Get(5, 715) == 0xFF0000 && picture.Get(1275, 715) == 0xFF00);
    CloseWindow();
}

static void TestSave() {
    CHECK(!SaveWindowImage("no-window.png"));
    Open();
    CHECK(!SaveWindowImage((std::filesystem::temp_directory_path() / "none" / "none" / "a.png").string().c_str()));
    CloseWindow();
}

static void TestQuit() {
    Open();
    CHECK(UpdateWindow());
    SDL_Event quit = {};
    quit.type = SDL_EVENT_QUIT;
    SDL_PushEvent(&quit);
    CHECK(!UpdateWindow());
    CloseWindow();
}

int main(int argc, char** argv) {
    const TestCase cases[] = {{"none", TestNone},       {"scale", TestScale}, {"shrink", TestShrink},
                              {"opacity", TestOpacity}, {"save", TestSave},   {"quit", TestQuit},
                              {"shape", TestShape}};
    return RunCase(cases, argc, argv);
}
