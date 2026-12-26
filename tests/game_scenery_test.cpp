// Runs the game's own loop in a made-up room with scenery and light: the objects that it makes, what it draws of them
// and in which colors, and what a room leaves behind.
#include <algorithm>
#include <cmath>
#include <string>
#include <utility>
#include <vector>

#include <SDL3/SDL_main.h>

#include "bindings/system.h"
#include "copy/copy.h"
#include "game/game.h"
#include "game_memory.h"
#include "made_up_model.h"
#include "picture.h"
#include "ps2host/time.h"
#include "ps2host/video.h"

extern "C" {
#include "game/lights.h"
#include "game/room.h"
#include "godhand/gameWork.h"
#include "godhand/heapArena.h"
#include "godhand/objScroll.h"
}

constexpr int kWidth = 512, kHeight = 448;
constexpr uint32_t kPlain = 0x80808080; // leaves a texture's colors as they are, and has full opacity
constexpr uint32_t kSky = 0x302010;

struct Part {
    float x, y, z;
    uint32_t color;
    int texture;
    uint32_t flags;
    int fog, blend;
    float speed = 0;
    float width = 1, angle = 0; // around z
};

// Every part is a square of 4 by 4.
static const Part kParts[] = {
    {-6, 0, 20, kPlain, 0, 0, 1, 0},    // on the left, in fog
    {6, 0, 20, kPlain, 0, 0, 0, 0},     // on the right, without
    {6, 1, 10, 0x40808080, 1, 0, 0, 5}, // in front of that, added to it with half of its opacity
    {-6, 0, 10, kPlain, 1, CMODEL_MESH_HIDDEN, 0, 0},
    {0, 0, 150, kPlain, 1, 0, 0, 0, 0, 2, 0.5f}, // turned, but too far away
    {0, 8, 20, kPlain, 2, 0, 0, 0, 0.25f}, // above, with a texture that moves
};
constexpr uint32_t kPartCount = std::size(kParts);

static Picture sPicture;

// The game's 16-bit floats, for a few values: a sign, 5 bits of exponent and 10 of fraction.
static uint32_t Half(float value) {
    int exponent;
    const float fraction = std::frexp(value, &exponent);
    return value == 0 ? 0 : static_cast<uint32_t>((exponent + 14) << 10 | static_cast<int>((fraction * 2 - 1) * 1024));
}

// A texture of 16 by 16 with one color on its left and one on its right.
static Bytes MakeTexture(uint32_t left, uint32_t right) {
    Bytes pixels(128);
    for (size_t i = 0; i < pixels.size(); i++) {
        pixels[i] = i % 8 < 4 ? 0x00 : 0x11;
    }
    std::vector<uint32_t> colors(16, right);
    colors[0] = left;
    return MakeImage(4, 16, 16, pixels, Words(colors));
}

static Bytes MakeScenery() {
    const Bytes one = Words({0, 0, 0, Pair(-1, -1)});
    std::vector<MadeUpMesh> meshes;
    for (const Part& part : kParts) {
        meshes.push_back({"part", part.flags, one, {MakeQuad(part.texture, 2, part.color)}});
    }
    Bytes model = MakeModel(meshes);
    for (uint32_t i = 0; i < kPartCount; i++) {
        const Part& part = kParts[i];
        uint32_t record;
        std::memcpy(&record, &model[0x10 + i * 4], 4);
        for (uint32_t axis = 0; axis < 3; axis++) {
            Put32(&model, record + 0x10 + axis * 4, Float(axis == 0 ? part.width : 1));
        }
        Put32(&model, record + 0x24, Float(part.angle));
        Put32(&model, record + 0x28, Float(part.x));
        Put32(&model, record + 0x2C, Float(part.y));
        Put32(&model, record + 0x30, Float(part.z));
        Put32(&model, record + 0x3C, static_cast<uint32_t>(part.fog | part.blend << 4) | Half(part.speed) << 16);
        Put32(&model, record + 0x44, Float(100)); // how far away it's drawn
    }
    const Bytes textures[] = {MakeTexture(0x80286496, 0x80286496), MakeTexture(0x80402000, 0x80402000),
                              MakeTexture(0x800000FF, 0x8000FF00)};
    const uint32_t size = static_cast<uint32_t>(textures[0].size());
    Bytes pack = Words({0x00584D54, 3, 0, 0, 0x20, 0x20 + size, 0x20 + size * 2, 0});
    for (const Bytes& texture : textures) {
        CHECK(texture.size() == size && size % 16 == 0);
        Append(&pack, texture);
    }
    return MakeNamedPack({{kTexturesTag, pack}, {kModelsTag, model}});
}

// Eight settings, all the same: half as much red, a sky, and fog between 10 and 50.
static Bytes MakeLights() {
    Bytes setting(0x70 + 0x104 + 4);
    const std::pair<uint32_t, uint32_t> values[] = {{0x00, Float(0.5f)}, {0x04, Float(1)},   {0x08, Float(1)},
                                                    {0x30, kSky},        {0x34, 0x00C08040}, {0x40, Float(10)},
                                                    {0x44, Float(50)}};
    for (const auto& [offset, value] : values) {
        Put32(&setting, offset, value);
    }
    Bytes data = Text(kLightsFormat);
    data.resize(4);
    for (int i = 0; i < 8; i++) {
        Append(&data, setting);
    }
    return data;
}

static Bytes MakeFullRoom() {
    return MakeNamedPack({{kSizesTag, Words({kPartCount | 2 << 16, 0x2000, 0, 0x4000, 2 | kPartCount << 16})},
                          {kSceneryTag, MakeScenery()},
                          {kLightsTag, MakeLights()}});
}

static unsigned FreeSize() {
    unsigned size = 0;
    for (Pointer<cHeapBlk> block = D_00754220.head; block != nullptr; block = block->next) {
        size += block->freeSize;
    }
    return size;
}

struct List {
    unsigned allocator, begin, end, limit;
};
static Pointer<List>&sAll = At<Pointer<List>>(0x00754C30), &sScenery = At<Pointer<List>>(0x00754C38);

static objScroll& PartOf(uint32_t number) {
    return *At<Pointer<objScroll>>(sScenery->begin + number * 4);
}

// A camera at 0 that looks along z. A place at a distance of z is 200 / z pixels from the middle for each unit, and its
// depth goes from 65535 at 1 to 1 at 200. The game keeps the matrix first in the camera.
static void AimCamera() {
    float* const matrix = Make<float>(0x100);
    const float slope = 65534.0f * 200 / 199;
    const float values[16] = {200, 0, 0, 0, 0, -200, 0, 0, 2048, 2048, 65535 - slope, 1, 0, 0, slope, 0};
    std::copy_n(values, 16, matrix);
    At<unsigned>(0x005CAFF0) = AddressOf(matrix);
}

static void RunFrames(int count) {
    for (int i = 0; i < count; i++) {
        Game_RunFrame();
    }
    sPicture = TakePicture();
}

// The color at a place that far from the middle.
static bool Is(int x, int y, uint32_t color, int tolerance = 1) {
    const uint32_t found = sPicture.At(kWidth / 2 + x, kHeight / 2 + y);
    if (Distance(found, color) <= tolerance) {
        return true;
    }
    SDL_Log("At %d, %d is %06x, not %06x", x, y, found, color);
    return false;
}

static void TestObjects() {
    CHECK(sAll->end - sAll->begin == kPartCount * 4 && sScenery->end - sScenery->begin == kPartCount * 4);
    for (uint32_t i = 0; i < kPartCount; i++) {
        const objScroll& part = PartOf(i);
        CHECK(part.actorId == 0 && part.meshNum == 1 && part.life == 1000);
        // It's made wider first, then turned.
        const float cosine = std::cos(kParts[i].angle), sine = std::sin(kParts[i].angle);
        CHECK(std::abs(part.mtx[0] - cosine * kParts[i].width) < 1e-5f);
        CHECK(std::abs(part.mtx[1] - sine * kParts[i].width) < 1e-5f);
        CHECK(std::abs(part.mtx[4] + sine) < 1e-5f && std::abs(part.mtx[5] - cosine) < 1e-5f && part.mtx[10] == 1);
        CHECK(part.mtx[12] == kParts[i].x && part.mtx[13] == kParts[i].y);
        CHECK(part.mtx[14] == kParts[i].z && part.mtx[15] == 1);
        CHECK(part.uvSpeed[0] == kParts[i].speed);
    }
}

static void TestPicture() {
    RunFrames(3);
    CHECK(Is(0, 0, kSky)); // nothing is drawn without a camera
    AimCamera();
    for (int i = 0; i < 400; i++) {
        cWorldLight_Move(&D_00604700); // the fog gets closer to the room's in each frame
    }
    RunFrames(2);
    CHECK(Is(0, 0, kSky));
    // A quarter of the first is fog: (75, 100, 40) and (64, 128, 192). Its middle is 60 pixels to the left.
    CHECK(Is(-60, 0, 0x4E6B48, 2) && Is(-41, 19, 0x4E6B48, 2) && Is(-79, -19, 0x4E6B48, 2));
    CHECK(Is(-60, 22, kSky) && Is(-38, 0, kSky));
    CHECK(Is(60, 15, 0x28644B)); // (75, 100, 40)
    // The added one is 120 pixels to the right, 20 higher and 80 wide. It has (0, 32, 64) and an opacity of half.
    CHECK(Is(120, -20, 0x302010 + 0x201000) && Is(120, 22, kSky));
    CHECK(Is(78, 0, 0x28644B) && Is(81, 0, 0x302010 + 0x201000));
}

// The texture is half red and half green. It moves by a quarter in each frame of the PS2's, so what's on the left
// changes every second one.
static void TestMoves() {
    int changes = 0;
    bool wasRed = false;
    for (int i = 0; i < 8; i++) {
        RunFrames(1);
        const uint32_t color = sPicture.At(kWidth / 2 - 15, kHeight / 2 - 80);
        const bool isRed = Distance(color, 0x00007F) <= 1;
        CHECK(isRed || Distance(color, 0x00FF00) <= 1);
        changes += i > 0 && isRed != wasRed;
        wasRed = isRed;
    }
    CHECK(changes >= 2);
}

int main(int, char**) {
    if (!StartPs2()) {
        return 1;
    }
    Ps2Host::SkipWaits(true);
    Ps2Host::RunHeadless();
    CHECK(Ps2Host::OpenWindow("test"));
    MakeFolder();
    const std::vector<std::pair<std::string, Bytes>> files = {
        {StartupFile(2), Pattern(300, 1)},      {StartupFile(4), Bytes(400)}, {StartupFile(1), Pattern(500, 3)},
        {ObjectFile(0x100), Pattern(600, 4)},   {kFont, Pattern(100, 6)},     {ObjectFile(kObject), Pattern(700, 5)},
        {RoomFile(kTitleRoom), MakeFullRoom()},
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
    CHECK(Copy::OpenGame(sFolder.string(), &error));
    CHECK(Game_Start());
    const auto enter = [] {
        int frames = 0;
        do {
            Game_RunFrame();
        } while (D_005CAC90.state != GAME_RUN_ROOM && ++frames < 100);
        CHECK(D_005CAC90.state == GAME_RUN_ROOM);
    };
    enter();
    TestObjects();
    TestPicture();
    TestMoves();

    // The room again, after a restart.
    const unsigned left = FreeSize();
    for (int i = 0; i < 2; i++) {
        D_007474A0.flags |= 0x8000;
        Game_RunFrame();
        enter();
        CHECK(FreeSize() == left);
        TestObjects();
    }
    RunFrames(3);
    CHECK(Is(60, 15, 0x28644B));
    Game_Stop();
    Copy::CloseGame();
    Ps2Host::CloseWindow();
    return Finish();
}
