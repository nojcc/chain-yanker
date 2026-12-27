// Opens a made-up room with a made-up player in it: where he stands, his bones, which of his meshes show, the pieces
// that hang from him, how he moves while he stands, and how the room's light falls on him.
#include <cmath>
#include <cstddef>
#include <string>
#include <utility>
#include <vector>

#include <SDL3/SDL_main.h>

#include "bindings/system.h"
#include "copy/copy.h"
#include "game/game.h"
#include "game_memory.h"
#include "made_up_floor.h"
#include "made_up_model.h"
#include "picture.h"
#include "ps2host/time.h"
#include "ps2host/video.h"
#include "tools/room_tools.h"

extern "C" {
#include "game/lights.h"
#include "game/model.h"
#include "game/room.h"
#include "godhand/cGameObj.h"
#include "godhand/gameWork.h"
unsigned cModel_getMeshPtr_14B730(unsigned model, unsigned name);
}

constexpr float kX = 3, kZ = -20, kFloor = 0.25f;
constexpr uint32_t kBoneCount = 30, kHangingBone = 0x11;                    // the bone that the pieces hang from
constexpr uint32_t kStandPart = 9, kOtherStandPart = 173, kPartCount = 175; // his motions
constexpr uint32_t kSkin = 0x50A0C8;                                        // (200, 160, 80)

// A leg: a thigh and a shin that are half a unit long, a foot and its toes. His body follows the two bones before.
constexpr uint32_t kThigh = 2, kShin = 3, kFoot = 4, kToes = 5;
constexpr float kLegX = 0.25f;
// These two turn while he stands, the first with a curve in bytes and the second with one in shorts.
constexpr uint32_t kTurning = 6, kTurningToo = 7, kStill = 8;

// The first bone is 1 above the ground, and the others hang from it, half a unit higher, apart from the leg.
static Bytes MakeBones(uint32_t count, float height) {
    std::vector<uint32_t> words;
    for (uint32_t i = 0; i < count; i++) {
        if (count > kToes && i >= kThigh && i <= kToes) {
            words.insert(words.end(), {Float(i == kThigh ? kLegX : 0), Float(i == kShin || i == kFoot ? -0.5f : 0), 0,
                                       Pair(-1, i == kThigh ? 0 : static_cast<int>(i) - 1)});
            continue;
        }
        words.insert(words.end(), {0, Float(i == 0 ? height : 0.5f), 0, Pair(-1, i == 0 ? -1 : 0)});
    }
    return Words(words);
}

// A standing square of 1 by 1 whose front is his back, as the camera sees him from there. Its lowest side is at y.
static Bytes MakeBack(float x, float y) {
    Bytes piece = MakePiece(0, 4, true);
    for (uint32_t i = 0; i < 4; i++) {
        const bool isRight = i & 1, isLow = i & 2;
        const float place[3] = {x + (isRight ? -0.5f : 0.5f), y + (isLow ? 0.0f : 1.0f), 0};
        for (uint32_t k = 0; k < 3; k++) {
            Put32(&piece, 0x20 + i * 16 + k * 4, Float(place[k]));
        }
        const uint32_t marks[] = {0x8000, 0x8000, 1, 0};
        Put32(&piece, 0x2C + i * 16, marks[i]);
        Put32(&piece, 0x60 + i * 4, 0x810000); // to -z
        Put32(&piece, 0x80 + i * 4, kPlain);
    }
    return piece;
}

struct MadeUpTrack {
    uint32_t bone, what, kind, count, legs, value; // the value, or where the curve is after the tracks
};

static Bytes MakeMotion(uint32_t frames, const std::vector<MadeUpTrack>& tracks, const Bytes& curves) {
    const auto start = static_cast<uint32_t>(8 + (tracks.size() + 1) * 12);
    Bytes motion = Text(kMotionFormat);
    motion.resize(4);
    Append(&motion, Words({frames | static_cast<uint32_t>(tracks.size()) << 16 | 1u << 24})); // it repeats
    for (const MadeUpTrack& track : tracks) {
        Append(&motion, Words({track.bone | track.what << 8 | track.kind << 12 | track.count << 16, track.legs,
                               track.kind == 0 ? track.value : start + track.value}));
    }
    Append(&motion, Words({0x7F, 0, 0}));
    Append(&motion, curves);
    return motion;
}

// From 0 to half a radian in 10 frames and back in 10, level at each of the three points. Halfway between two points,
// it's halfway between their values.
static Bytes MakeStand() {
    // A 16-bit float for 1/256: an exponent of 39 stands for -8
    Bytes curves = Words({0x4E000000, 0, 0});
    Append(&curves, Words({0, 10 | 128 << 8, 10}));
    Append(&curves, Words({0, Float(1.0f / 256), 0, 0, 0, 0}));
    Append(&curves, Words({0, 0, 10 | 128 << 16, 0, 20, 0}));
    // The leg's marks are on its first bone, and its foot goes to a place in the model.
    return MakeMotion(21,
                      {{kThigh, 3, 0, 0, 1, 0},
                       {kFoot, 0, 0, 0, 0, Float(kLegX)},
                       {kFoot, 1, 0, 0, 0, Float(0.2f)},
                       {kFoot, 2, 0, 0, 0, 0},
                       {kTurning, 5, 1, 3, 0, 0},
                       {kTurningToo, 5, 3, 3, 0, 24}},
                      curves);
}

// The other way he stands: nothing turns.
static Bytes MakeOtherStand() {
    return MakeMotion(6, {{kTurning, 5, 0, 0, 0, 0}, {kTurningToo, 5, 0, 0, 0, 0}}, {});
}

static Bytes MakePlayer(uint32_t bones, const std::vector<std::string>& names) {
    std::vector<MadeUpMesh> meshes;
    for (size_t i = 0; i < names.size(); i++) {
        // The first is his body. The others are beside him, one above the other.
        const Bytes piece = i == 0 ? MakeBack(0, 0) : MakeBack(5, static_cast<float>(i));
        meshes.push_back({names[i], 0, MakeBones(bones, 1), {piece}});
    }
    const Bytes skin = MakeHalves(0x80000000 | kSkin, 0x80000000 | kSkin);
    std::vector<std::pair<std::string, Bytes>> parts(kPartCount, {"ELS", Bytes(16)});
    parts[0] = {kBodyTag, MakeModel(meshes)};
    parts[1] = {kSkinTag, MakeTexturePack({skin})};
    parts[kStandPart].second = MakeStand();
    parts[kOtherStandPart].second = MakeOtherStand();
    return MakeNamedPack(parts);
}

// A light that shines to -z, from the camera to the player, on everything.
static Bytes MakeLight() {
    Bytes light(sizeof(cWorldLightRec));
    const std::pair<size_t, uint32_t> values[] = {
        {offsetof(cWorldLightRec, v20) + 8, Float(-1)},    {offsetof(cWorldLightRec, v30), Float(0.5f)},
        {offsetof(cWorldLightRec, v30) + 4, Float(0.25f)}, {offsetof(cWorldLightRec, f40), Float(0.0001f)},
        {offsetof(cWorldLightRec, f44), Float(0.0001f)},   {offsetof(cWorldLightRec, flags), 0x80000001},
    };
    for (const auto& [offset, value] : values) {
        Put32(&light, offset, value);
    }
    return light;
}

// A flat floor of 20 by 20 around the starting place.
static Bytes MakeGround() {
    const float left = kX - 10, right = kX + 10, back = kZ - 10, front = kZ + 10;
    const Bytes corners =
        Places({{left, kFloor, back}, {left, kFloor, front}, {right, kFloor, front}, {right, kFloor, back}});
    return MakeFloorFile({{{0, 1, 2, 3}, 0, {0, 2, 0, 0, 0, 1}, 0, kSquare}}, corners, Places({{0, 1, 0}}),
                         Words({0, 0x100, 0, 0}), Words({0, 1 << 8}), Words({0}),
                         {left, kFloor, back, right, kFloor + 1, front, 20, 2, 20}, 1);
}

static bool OpenGame(const Bytes& player) {
    // The street without its scenery
    const Bytes street =
        MakeNamedPack({{kSizesTag, Words({2 | 2 << 16, 0x8000, 0, 0x8000, 50 | 30 << 16})}, // 50 bones and 30 meshes
                       {kLightsTag, MakeLights(MakeLight(), 0.25f)},
                       {kFloorTag, MakeNamedPack({{kGroundTag, MakeGround()}})}});
    std::vector<std::pair<std::string, Bytes>> files = {
        {StartupFile(2), Pattern(300, 1)},
        {StartupFile(4), Bytes(400)},
        {StartupFile(1), Pattern(500, 3)},
        {ObjectFile(0x101), MakePlayer(3, {"piece"})},
        {ObjectFile(kObject), Pattern(700, 5)},
        {kFont, Pattern(100, 6)},
        {RoomFile(kTitleRoom), MakeRoom()},
        {RoomFile(kFirstRoom), street},
        {StartupFile(kPlacesFile), MakePlaces(kFirstRoom, kX, 0.5f, kZ, 180)},
    };
    if (!player.empty()) {
        files.push_back({ObjectFile(0x100), player});
    }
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
    if (!Copy::OpenGame(sFolder.string(), &error) || !Game_Start()) {
        return false;
    }
    RoomTools_OpenRoom(kFirstRoom, 0);
    for (int i = 0; i < 500; i++) {
        const bool isOpen = RoomTools_Step();
        Game_RunFrame();
        if (isOpen) {
            Game_RunFrame();
            Game_RunFrame();
            return true;
        }
    }
    return false;
}

static void CloseGame() {
    Game_Stop();
    Copy::CloseGame();
}

static bool IsNear(float a, float b) {
    if (std::abs(a - b) < 0.0001f) {
        return true;
    }
    SDL_Log("%g isn't %g", a, b);
    return false;
}

static bool IsAt(const cParts& bone, float x, float y, float z) {
    return IsNear(bone.mtx[12], x) && IsNear(bone.mtx[13], y) && IsNear(bone.mtx[14], z);
}

static cGameObj& Player() {
    return *static_cast<cGameObj*>(static_cast<void*>(D_007474A0.playerObj));
}

static const cParts& Bone(const cGameObj& object, uint32_t number) {
    return *static_cast<const cParts*>(static_cast<const void*>(object.children[number]));
}

static bool IsShown(const char* name) {
    const unsigned number = cModel_getMeshPtr_14B730(AddressOf(&Player()), AddressOf(MakeText(name)));
    const auto* node = static_cast<const cModelNode*>(PointerTo(number));
    return node != nullptr && !(node->dispFlags & CMODEL_NODE_HIDE);
}

static void TestPlace() {
    const cGameObj& player = Player();
    CHECK(player.partNum == kBoneCount);
    CHECK(IsNear(player.pos->x, kX) && IsNear(player.pos->y, kFloor) && IsNear(player.pos->z, kZ));
    CHECK(IsNear(std::abs(player.rot.y), 3.14159265f));
    CHECK(IsAt(Bone(player, 0), kX, kFloor + 1, kZ) && IsAt(Bone(player, kStill), kX, kFloor + 1.5f, kZ));
    // He has turned around: his front, which is z, is to -z.
    CHECK(IsNear(Bone(player, kStill).mtx[10], -1) && IsNear(Bone(player, kStill).mtx[0], -1));
    // Each bone knows where it is in the model, for the vertices.
    CHECK(IsNear(Bone(player, 0).invPos.y, -1) && IsNear(Bone(player, kStill).invPos.y, -1.5f));
}

static float TurnOf(uint32_t bone) {
    const float* matrix = Bone(Player(), bone).mtx;
    return std::atan2(matrix[1], -matrix[0]); // he has turned around
}

// He stands for ten seconds, and goes from one motion to the other now and then.
static void TestStanding() {
    const cGameObj& player = Player();
    int checkedCount = 0, changeCount = 0, repeatCount = 0;
    float last = TurnOf(kTurning), lastFrame = player.motionFrame;
    const char* motion = player.motion;
    for (int i = 0; i < 600; i++) {
        Game_RunFrame();
        // The steepest that the curve gets is 0.075 in a frame. While he goes over to the other motion, that's a
        // tenth of the way in each frame, which can add 0.05.
        const float turn = TurnOf(kTurning);
        CHECK(std::abs(turn - last) < 0.13f);
        last = turn;
        changeCount += player.motion != motion;
        repeatCount += player.motion == motion && player.motionFrame < lastFrame;
        motion = player.motion;
        lastFrame = player.motionFrame;
        CHECK(IsNear(player.pos->x, kX) && IsNear(player.pos->y, kFloor) && IsNear(player.pos->z, kZ));
        const auto* header = static_cast<const unsigned char*>(static_cast<const void*>(motion));
        if (header[4] != 21 || player.blend != 0) {
            continue;
        }
        // The frame that shows is the one before.
        const float frame = lastFrame - 1;
        const bool isHalfway = frame == 5 || frame == 15;
        if (isHalfway || frame == 10 || frame == 20) {
            const float expected = isHalfway ? 0.25f : frame == 10 ? 0.5f : 0;
            CHECK(IsNear(turn, expected) && IsNear(TurnOf(kTurningToo), expected));
            checkedCount++;
        }
        // His hip is 1 above the floor and his foot 0.2, so the knee is 0.3 in front of the line between them: two
        // triangles with sides of 0.3, 0.4 and 0.5. His front is to -z.
        CHECK(IsAt(Bone(player, kThigh), kX - kLegX, kFloor + 1, kZ));
        CHECK(IsAt(Bone(player, kShin), kX - kLegX, kFloor + 0.6f, kZ - 0.3f));
        CHECK(IsAt(Bone(player, kFoot), kX - kLegX, kFloor + 0.2f, kZ));
    }
    CHECK(checkedCount > 10 && changeCount > 0 && repeatCount > 0);
}

// Of the meshes for a hand, only the first shows until a motion asks for another.
static void TestMeshes() {
    CHECK(IsShown("body") && IsShown("cape") && IsShown("first"));
    CHECK(IsShown("left1") && !IsShown("left2") && !IsShown("left3") && !IsShown("left4"));
    CHECK(IsShown("right1") && !IsShown("right2") && !IsShown("right3") && !IsShown("right4"));
}

static void TestPieces() {
    const cGameObj* pieces = At<Pointer<cGameObj>>(0x00747A98);
    CHECK(pieces != nullptr && pieces != &Player() && pieces->partNum == 3);
    if (pieces == nullptr) {
        return;
    }
    const cParts& bone = Bone(*pieces, 0);
    CHECK(static_cast<const void*>(bone.parent) == &Bone(Player(), kHangingBone));
    // This program has (5, 6, 7) for how far they are from the bone, which has turned around with him.
    CHECK(IsAt(bone, kX - 5, kFloor + 1.5f + 6, kZ - 7));
}

// What the camera sees at a place: 256 by 224 is the middle of the picture.
static uint32_t ColorAt(const cVec& place) {
    const float* matrix = &At<float>(At<unsigned>(0x005CAFF0));
    float seen[4];
    for (int i = 0; i < 4; i++) {
        seen[i] = place.x * matrix[i] + place.y * matrix[4 + i] + place.z * matrix[8 + i] + matrix[12 + i];
    }
    const Picture picture = TakePicture();
    const int x = static_cast<int>(seen[0] / seen[3] - 2048 + 256),
              y = static_cast<int>(seen[1] / seen[3] - 2048 + 224);
    CHECK(x >= 0 && x < picture.width && y >= 0 && y < picture.height);
    return picture.At(x, y);
}

static bool HasColor(float x, float y, uint32_t color) {
    const uint32_t found = ColorAt({kX + x, kFloor + y, kZ, 1});
    if (Distance(found, color) <= 2) {
        return true;
    }
    SDL_Log("%06X at %g, %g isn't %06X", found, x, y, color);
    return false;
}

// A quarter of the light comes from everywhere, and the lamp adds a half of red and a quarter of green.
static void TestLight() {
    CHECK(HasColor(0.25f, 0.5f, 0x145096)); // (200 * 0.75, 160 * 0.5, 80 * 0.25)
    CHECK(HasColor(-0.25f, 0.5f, 0x145096));
    CHECK(HasColor(0.8f, 0.5f, kSky));
    // From the side, there's none of the lamp's light on him.
    D_00604700.light[0].v20[0] = 1;
    D_00604700.light[0].v20[2] = 0;
    Game_RunFrame();
    Game_RunFrame();
    CHECK(HasColor(0.25f, 0.5f, 0x142832));
}

int main(int, char**) {
    if (!StartPs2()) {
        return 1;
    }
    Ps2Host::SkipWaits(true);
    Ps2Host::RunHeadless();
    CHECK(Ps2Host::OpenWindow("test"));
    MakeFolder();
    std::vector<std::string> names = {"body"};
    names.insert(names.end(), std::begin(kPlayerMeshes), std::end(kPlayerMeshes));
    CHECK(OpenGame(MakePlayer(kBoneCount, names)));
    TestPlace();
    TestMeshes();
    TestPieces();
    TestStanding();
    TestLight();
    CloseGame();
    // A file without a model, and none at all: the room opens without him.
    for (const Bytes& file : {MakeNamedPack({{"ELS", Bytes(16)}}), Bytes()}) {
        CHECK(OpenGame(file));
        CHECK(Player().partNum == 0 && IsNear(Player().pos->y, kFloor));
        CloseGame();
    }
    Ps2Host::CloseWindow();
    return Finish();
}
