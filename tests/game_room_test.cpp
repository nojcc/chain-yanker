// Runs the game's own loop without a room that it can use, and without the files that it starts with.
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
    TestBadRooms();
    TestMissingStartupFiles();
    return Finish();
}
