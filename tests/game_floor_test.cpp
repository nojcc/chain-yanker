// Looks for the floor and the walls of a made-up room along lines whose ends are worked out by hand.
#include <cmath>
#include <vector>

#include <SDL3/SDL_main.h>

#include "game_memory.h"
#include "made_up_model.h"

extern "C" {
#include "game/data.h"
#include "game/floor.h"
#include "godhand/cCollisionSolid.h"
#include "godhand/cGrid.h"
}

struct Face {
    std::vector<uint32_t> corners;
    uint32_t normal;
    // Which corners have the lowest and the highest x, y and z.
    std::vector<uint32_t> ends;
    uint32_t info;
    uint32_t flags = 0;
};

constexpr uint32_t kSquare = 1, kOff = 2;
constexpr int kWalls = 1, kFloors = 2, kCeilings = 4, kEverything = 7;
constexpr int kStone = 0x100, kWood = 0x200, kGlass = 0x400;

static cGrid& sGrid = At<cGrid>(0x005CAE50);

static Bytes Places(const std::vector<std::vector<float>>& places) {
    std::vector<uint32_t> words;
    for (const std::vector<float>& place : places) {
        for (const float value : place) {
            words.push_back(Float(value));
        }
    }
    return Words(words);
}

// From the left: a flat floor, with a wall across it at x = -5 that faces right, and from x = 0 on a slope that goes
// up by half as much as it goes to the right. The slope is one triangle, for z above 2 * x - 10. A second floor that
// is off is above the first.
static Bytes MakeFloor() {
    const std::vector<Face> faces = {
        {{0, 1, 2, 3}, 0, {0, 2, 0, 0, 0, 1}, 0, kSquare},
        {{4, 5, 6, 7}, 1, {0, 0, 0, 1, 0, 2}, 1, kSquare},
        {{8, 9, 10, 0}, 2, {0, 2, 0, 2, 0, 1}, 2},
        {{11, 12, 13, 14}, 0, {0, 2, 0, 0, 0, 1}, 0, kSquare | kOff},
    };
    const float root = std::sqrt(5.0f);
    const Bytes corners = Places({{-10, 0, -10},
                                  {-10, 0, 10},
                                  {0, 0, 10},
                                  {0, 0, -10},
                                  {-5, 0, -10},
                                  {-5, 4, -10},
                                  {-5, 4, 10},
                                  {-5, 0, 10},
                                  {0, 0, -10},
                                  {0, 0, 10},
                                  {10, 5, 10},
                                  {-10, 3, -10},
                                  {-10, 3, 10},
                                  {0, 3, 10},
                                  {0, 3, -10}});
    const Bytes normals = Places({{0, 1, 0}, {1, 0, 0}, {-1 / root, 2 / root, 0}});
    const Bytes infos = Words({0, kStone, 0, 0, 0, kWood, 0, 0, 0, kGlass, 0, 0});
    Bytes list;
    for (const Face& face : faces) {
        uint32_t ends = 0;
        for (uint32_t i = 0; i < 6; i++) {
            ends |= face.ends[i] << i * 2;
        }
        Append(&list, Words({face.corners[0] | face.corners[1] << 16, face.corners[2] | face.corners[3] << 16,
                             face.normal | ends << 16, face.info, face.flags}));
    }
    // Two cells beside each other. The left one has a wall, then two floors. The right one has a floor.
    const Bytes cells = Words({0, 1 | 2 << 8, 3, 1 << 8}), numbers = Words({1 | 0 << 16, 3 | 2 << 16});

    Bytes data(0x70);
    const auto add = [&data](uint32_t at, const Bytes& part) {
        Put32(&data, at, static_cast<uint32_t>(data.size()));
        Append(&data, part);
    };
    add(0x04, infos);
    add(0x08, corners);
    add(0x0C, normals);
    add(0x10, list);
    add(0x14, cells);
    add(0x18, numbers);
    const float sizes[] = {-10, 0, -10, 10, 5, 10, 10, 6, 21}; // the lowest place, the highest, and a cell's size
    for (uint32_t i = 0; i < 9; i++) {
        Put32(&data, 0x30 + i * 4, Float(sizes[i]));
    }
    Put32(&data, 0x60, 2 | 1 << 16);
    Put32(&data, 0x64, 1);
    return data;
}

static bool Near(float a, float b) {
    return std::abs(a - b) < 0.0001f;
}

static bool Is(const cVec& place, float x, float y, float z) {
    return Near(place.x, x) && Near(place.y, y) && Near(place.z, z);
}

struct Result {
    int found;
    cVec place, normal;
};

static Result Look(const cVec& from, const cVec& to, int kinds = kEverything, int without = 0, int single = 1) {
    static cVec* const vectors = Make<cVec>(4);
    vectors[0] = from;
    vectors[1] = to;
    vectors[2] = vectors[3] = {77, 77, 77, 1};
    const int found = ChkLine(AddressOf(&vectors[0]), AddressOf(&vectors[1]), AddressOf(&vectors[2]),
                              AddressOf(&vectors[3]), kinds, without, 0, 0, 0, 0, 0, 0, single);
    return {found, vectors[2], vectors[3]};
}

static void TestFloors() {
    for (const int single : {0, 1}) {
        const Result down = Look({-8, 2, 1, 1}, {-8, -2, 1, 1}, kEverything, 0, single);
        CHECK(down.found && Is(down.place, -8, 0, 1) && Is(down.normal, 0, 1, 0));
        // At x = 4 the slope is at 2, and it goes from z = -2 on.
        const Result slope = Look({4, 4, 9, 1}, {4, 0, 9, 1}, kEverything, 0, single);
        CHECK(slope.found && Is(slope.place, 4, 2, 9) && Is(slope.normal, -0.4472136f, 0.8944272f, 0));
        CHECK(Look({4, 4, -1.9f, 1}, {4, 0, -1.9f, 1}, kEverything, 0, single).found);
        const Result beside = Look({4, 4, -2.1f, 1}, {4, 0, -2.1f, 1}, kEverything, 0, single);
        CHECK(!beside.found && Is(beside.place, 77, 77, 77) && Is(beside.normal, 77, 77, 77));
        // Only from the front
        CHECK(!Look({-8, -2, 1, 1}, {-8, 2, 1, 1}, kEverything, 0, single).found);
        CHECK(!Look({4, 0, 9, 1}, {4, 4, 9, 1}, kEverything, 0, single).found);
        // Too short, and outside of the room
        CHECK(!Look({-8, 2, 1, 1}, {-8, 0.5f, 1, 1}, kEverything, 0, single).found);
        CHECK(!Look({-8, 2, 11, 1}, {-8, -2, 11, 1}, kEverything, 0, single).found);
    }
    // From far away, in parts of 8. The end of the seventh is below the floor.
    const Result far = Look({-8, 50, 1, 1}, {-8, -50, 1, 1});
    CHECK(far.found && Is(far.place, -8, 0, 1));
    CHECK(!Look({-8, 1, 1, 1}, {-8, 1, 1, 1}).found);
}

static void TestWalls() {
    // Goes through the wall at half of the way, and through the floor at two thirds.
    const cVec from = {-2, 2, 0, 1}, to = {-8, -1, 0, 1};
    for (const int single : {0, 1}) {
        const Result wall = Look(from, to, kEverything, 0, single);
        CHECK(wall.found && Is(wall.place, -5, 0.5f, 0) && Is(wall.normal, 1, 0, 0));
        const Result floor = Look(from, to, kFloors, 0, single);
        CHECK(floor.found && Is(floor.place, -6, 0, 0) && Is(floor.normal, 0, 1, 0));
        CHECK(Is(Look(from, to, kWalls, 0, single).place, -5, 0.5f, 0));
        CHECK(Is(Look(from, to, kEverything, kWood, single).place, -6, 0, 0));
        CHECK(!Look(from, to, kEverything, kWood | kStone, single).found);
        CHECK(!Look(from, to, kCeilings, 0, single).found);
        // Over the wall
        CHECK(Is(Look({-2, 5.5f, 0, 1}, {-8, 3.5f, 0, 1}, kEverything, 0, single).place, 77, 77, 77));
    }
}

// What is on the way, whichever is nearer.
static void TestInfos() {
    cVec* const ends = Make<cVec>(2);
    ends[0] = {-2, 2, 0, 1};
    ends[1] = {-8, -1, 0, 1};
    Pointer<AK_HIT_INFO>* const infos = Make<Pointer<AK_HIT_INFO>>(3);
    unsigned* const count = Make<unsigned>();
    const auto look = [&](int most, int single) {
        infos[0] = infos[1] = infos[2] = nullptr;
        *count = 77;
        return ChkLine(AddressOf(&ends[0]), AddressOf(&ends[1]), 0, 0, kEverything, 0, AddressOf(infos), most,
                       static_cast<int>(AddressOf(count)), 0, 0, 0, single);
    };
    const auto kindOf = [&](int i) { return At<uint32_t>(infos[i].address + 4); };
    CHECK(look(3, 0) && *count == 2 && kindOf(0) == kWood && kindOf(1) == kStone && infos[2] == nullptr);
    CHECK(look(1, 0) && *count == 1 && kindOf(0) == kWood && infos[1] == nullptr);
    CHECK(look(3, 1) && *count == 1 && kindOf(0) == kWood && infos[1] == nullptr);
}

int main(int, char**) {
    if (!StartPs2()) {
        return 1;
    }
    std::strcpy(&At<char>(0x0041D418), "GND");
    std::strcpy(&At<char>(0x0041D420), "GRD");
    const Bytes file = MakeNamedPack({{"GND", MakeNamedPack({{"GRD", MakeFloor()}})}});
    unsigned char* const room = Make<unsigned char>(file.size());
    std::memcpy(room, file.data(), file.size());
    CHECK(!Look({-8, 2, 1, 1}, {-8, -2, 1, 1}).found);
    At<unsigned>(0x00747A4C) = AddressOf(room);
    func_0012E670(&sGrid);
    TestFloors();
    TestWalls();
    TestInfos();
    InitZeroAndSetup_12E800(&sGrid); // when the player leaves the room
    CHECK(!Look({-8, 2, 1, 1}, {-8, -2, 1, 1}).found);
    return Finish();
}
