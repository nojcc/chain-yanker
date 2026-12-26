// Runs the game's own loop on a small made-up room: how it's set up, what happens in a frame, a restart, and
// files that are missing or damaged. There's nothing in the room, and no window.
#include <string>
#include <utility>
#include <vector>

#include <SDL3/SDL_main.h>

#include "bindings/system.h"
#include "copy/copy.h"
#include "game/game.h"
#include "game_memory.h"
#include "made_up_game.h"
#include "ps2host/time.h"

extern "C" {
#include "game/data.h"
#include "game/room.h"
#include "godhand/cScenario.h"
#include "godhand/gameWork.h"
#include "godhand/heapArena.h"
}

using Files = std::vector<std::pair<std::string, Bytes>>;

static bool OpenGame(const Files& files) {
    std::vector<std::pair<std::string, uint32_t>> list;
    std::vector<Bytes> contents;
    for (const auto& [name, data] : files) {
        list.push_back({name, static_cast<uint32_t>(data.size())});
        contents.push_back(data);
    }
    Save("_DATA.AFS", MakeAfs(contents));
    Save("GODHAND.FST", MakeListOf(list));
    Save("SLUS_215.03", MakeGameProgram({ScreenSize(64, 32)})); // nothing here looks at the picture
    std::string error;
    CHECK(Copy::OpenGame(sFolder.string(), &error));
    return Game_Start() != 0;
}

static void CloseGame() {
    Game_Stop();
    Copy::CloseGame();
}

static const Files kFiles = {
    {StartupFile(2), Pattern(300, 1)},    {StartupFile(4), Bytes(400)}, {StartupFile(1), Pattern(500, 3)},
    {ObjectFile(0x100), Pattern(600, 4)}, {kFont, Pattern(100, 6)},     {ObjectFile(kObject), Pattern(700, 5)},
    {RoomFile(kTitleRoom), MakeRoom()},
};

static Files Without(const std::string& name) {
    Files files = kFiles;
    std::erase_if(files, [&](const auto& file) { return file.first == name; });
    return files;
}

// Runs the game until it's in a state, and returns the states that it was in, in order.
static std::vector<int> RunUntil(int state) {
    std::vector<int> states;
    for (int i = 0; i < 100 && (states.empty() || states.back() != state); i++) {
        Game_RunFrame();
        if (states.empty() || states.back() != D_005CAC90.state) {
            states.push_back(D_005CAC90.state);
        }
    }
    return states;
}

// The heap that the room's file and lists come from: how much is left in it.
static unsigned FreeSize() {
    unsigned size = 0;
    for (Pointer<cHeapBlk> block = D_00754220.head; block != nullptr; block = block->next) {
        size += block->freeSize;
    }
    return size;
}

// One of the game's lists of objects, by the addresses of its places. There's none until the room makes it.
struct List {
    unsigned allocator, begin, end, limit;
};
static Pointer<List>&sAll = At<Pointer<List>>(0x00754C30), &sScenery = At<Pointer<List>>(0x00754C38),
       &sOthers = At<Pointer<List>>(0x00754C58);

static bool IsEmpty(const Pointer<List>& list, unsigned places) {
    return list != nullptr && list->begin != 0 && list->end == list->begin && list->limit == list->begin + places * 4;
}

static void CheckLists() {
    CHECK(IsEmpty(sAll, kSceneryCount + kObjectCount));
    CHECK(IsEmpty(sScenery, kSceneryCount) && IsEmpty(sOthers, kObjectCount));
    CHECK(D_00754C20.size == kSceneryCount * 0x380 + 0x20 && D_00754240.size == 0x4000 && D_00754C10.size == 0x2000);
}

static int sMoves;

static void CountMove() {
    sMoves++;
}

// Every frame calls the room's function, unless the game is held.
static void TestFrames() {
    RoomRecord& record = D_003C26C0[0];
    CHECK(record.prepare.address == 0 && record.start.address != 0);
    CHECK(record.move.address == 0); // this game has no files for a title screen
    record.move = Share(CountMove);
    for (int i = 0; i < 5; i++) {
        Game_RunFrame();
    }
    CHECK(sMoves == 5);
    D_007474A0.flags5D8 |= 0x10000;
    Game_RunFrame();
    CHECK(sMoves == 5);
    D_007474A0.flags5D8 &= ~0x10000u;
    Game_RunFrame();
    CHECK(sMoves == 6);
}

static void TestRoom() {
    CHECK(OpenGame(kFiles));
    CHECK((RunUntil(GAME_RUN_ROOM) ==
           std::vector<int>{GAME_NEW, GAME_LOAD, GAME_CLEAR_STAGE, GAME_ENTER_ROOM, GAME_RUN_ROOM}));
    CHECK(D_007474A0.room == kTitleRoom && D_003C2F84->script.address == AddressOf(&D_003C26C0[0]));
    const Bytes room = MakeRoom();
    CHECK(D_007474A0.pack != nullptr && std::memcmp(D_007474A0.pack, room.data(), room.size()) == 0);
    CheckLists();
    TestFrames();

    // A restart goes through all of it again. It leaves nothing behind in the heap.
    const unsigned left = FreeSize();
    for (int i = 0; i < 3; i++) {
        D_007474A0.flags |= 0x8000;
        Game_RunFrame();
        CHECK(Ps2_ThreadCount() == 0 && sAll == nullptr);
        CHECK(RunUntil(GAME_RUN_ROOM).back() == GAME_RUN_ROOM);
        CheckLists();
        CHECK(FreeSize() == left);
    }
    CHECK(D_003C26C0[0].move.address == 0);
    CloseGame();
}

// Without a room that it can use, the game goes on with an empty screen.
static void TestBadRooms() {
    const Files games[] = {Without(RoomFile(kTitleRoom)), [] {
                               Files files = Without(RoomFile(kTitleRoom));
                               files.push_back({RoomFile(kTitleRoom), MakePack({Bytes(20)}, "ELSE")});
                               return files;
                           }()};
    for (const Files& files : games) {
        CHECK(OpenGame(files));
        CHECK(RunUntil(GAME_STOPPED).back() == GAME_STOPPED);
        const int frame = D_007474A0.frame;
        for (int i = 0; i < 10; i++) {
            Game_RunFrame();
        }
        CHECK(D_007474A0.frame == frame + 10 && D_005CAC90.state == GAME_STOPPED);
        CloseGame();
    }
}

// The game uses these without a check, so it doesn't start without them.
static void TestMissingStartupFiles() {
    for (const int file : {1, 2, 4}) {
        CHECK(!OpenGame(Without(StartupFile(file))));
        CloseGame();
    }
}

int main(int, char**) {
    if (!StartPs2()) {
        return 1;
    }
    Ps2Host::SkipWaits(true);
    MakeFolder();
    TestRoom();
    TestBadRooms();
    TestMissingStartupFiles();
    return Finish();
}
