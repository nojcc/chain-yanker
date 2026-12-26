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
#include "godhand/cCamera.h"
#include "godhand/gameWork.h"
#include "godhand/objScroll.h"
}

constexpr int kWidth = 512, kHeight = 448;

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
    {-6, 0, -20, kPlain, 0, 0, 1, 0},    // on the left, in fog
    {6, 0, -20, kPlain, 0, 0, 0, 0},     // on the right, without
    {6, 1, -10, 0x40808080, 1, 0, 0, 5}, // in front of that, added to it with half of its opacity
    {-6, 0, -10, kPlain, 1, CMODEL_MESH_HIDDEN, 0, 0},
    {0, 0, -150, kPlain, 1, 0, 0, 0, 0, 2, 0.5f}, // turned, but too far away
    {0, 8, -20, kPlain, 2, 0, 0, 0, 0.25f},       // above, with a texture that moves
};
constexpr uint32_t kPartCount = std::size(kParts);

static Picture sPicture;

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
    const std::vector<Bytes> textures = {MakeHalves(0x80286496, 0x80286496), MakeHalves(0x80402000, 0x80402000),
                                         MakeHalves(0x800000FF, 0x8000FF00)};
    return MakeNamedPack({{kTexturesTag, MakeTexturePack(textures)}, {kModelsTag, model}});
}

static Bytes MakeFullRoom() {
    return MakeNamedPack({{kSizesTag, Words({kPartCount | 2 << 16, 0x2000, 0, 0x4000, 2 | kPartCount << 16})},
                          {kSceneryTag, MakeScenery()},
                          {kLightsTag, MakeLights()}});
}

struct List {
    unsigned allocator, begin, end, limit;
};
static Pointer<List>&sAll = At<Pointer<List>>(0x00754C30), &sScenery = At<Pointer<List>>(0x00754C38);

static objScroll& PartOf(uint32_t number) {
    return *At<Pointer<objScroll>>(sScenery->begin + number * 4);
}

// Puts the game's camera at 0, where it looks along -z. A place at a distance of z is 200 / z pixels from the middle
// for each unit along x, and 224 / 0.96 / z for each along y.
static void AimCamera() {
    cCamera& camera = *At<Pointer<cCamera>>(0x005CAFF0);
    camera.eye = {0, 0, 0, 1};
    camera.target = {0, 0, -1, 1};
    camera.fov = static_cast<float>(std::atan(0.96) * 360 / 3.14159265358979);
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
    AimCamera();
    for (int i = 0; i < 400; i++) {
        cWorldLight_Move(&D_00604700); // the fog gets closer to the room's in each frame
    }
    RunFrames(2);
    CHECK(Is(0, 0, kSky));
    // A quarter of the first is fog: (75, 100, 40) and (64, 128, 192). Its middle is 60 pixels to the left.
    CHECK(Is(-60, 0, 0x4E6B48, 2) && Is(-41, 19, 0x4E6B48, 2) && Is(-79, -19, 0x4E6B48, 2));
    CHECK(Is(-60, 26, kSky) && Is(-38, 0, kSky));
    CHECK(Is(60, 15, 0x28644B)); // (75, 100, 40)
    // The added one is 120 pixels to the right, 23 higher and 80 wide. It has (0, 32, 64) and an opacity of half.
    CHECK(Is(120, -20, 0x302010 + 0x201000) && Is(120, 26, kSky));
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
    AimCamera(); // it starts again with the room
    RunFrames(3);
    CHECK(Is(60, 15, 0x28644B));
    Game_Stop();
    Copy::CloseGame();
    Ps2Host::CloseWindow();
    return Finish();
}
