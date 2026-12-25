// Loads made-up banks of sound effects with the game's sound manager, and plays from them. The
// sounds are flat, so that how loud each side is shows which one plays.
#include <cstdlib>
#include <iterator>
#include <string>
#include <utility>
#include <vector>

#include <SDL3/SDL_main.h>

#include "audio/mixer.h"
#include "copy/copy.h"
#include "game/game.h"
#include "made_up_bank.h"
#include "made_up_game.h"
#include "ps2host/audio.h"
#include "ps2host/time.h"

#include "game/decomp.h"

extern "C" {
#include "game/sound.h"
#include "godhand/SndEntry.h"
#include "godhand/gameWork.h"
extern int D_003C1180, D_003C118C; // the size of the screen
}

using MadeUpBank::Effect;
using MadeUpBank::Sound;

using Files = std::vector<std::pair<std::string, Bytes>>;

static const char* const kFirst = "noise/first.x";
static const char* const kThird = "noise/third.x";
static const char* const kRoom = "noise/b2_32.x";
static const char* const kAnyRoom = "noise/b2_256.x";
enum { BANK_FIRST = 0, BANK_ROOM = 2, BANK_THIRD = 3 };

static Bytes MakeBank(int number, const std::vector<Effect>& effects, const std::vector<Sound>& sounds) {
    return MadeUpBank::MakeFile(kBankTag, number, MadeUpBank::MakeList(effects), sounds);
}

static void OpenGame(const Files& banks) {
    Files files = {
        {StartupFile(2), Pattern(300, 1)},    {StartupFile(4), Bytes(400)},           {StartupFile(1), Pattern(500, 3)},
        {ObjectFile(0x100), Pattern(600, 4)}, {ObjectFile(kObject), Pattern(700, 5)}, {kFont, Pattern(100, 6)},
    };
    files.insert(files.end(), banks.begin(), banks.end());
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
}

static void CloseGame() {
    Game_Stop();
    func_002CA040(&D_005FEE00);
    Copy::CloseGame();
}

// Runs the game for some frames, and returns what plays in the middle of the last one. A frame
// is 6 blocks here, a little less than the game's.
static int Run(int frames) {
    int middle = 0;
    for (int i = 0; i < frames; i++) {
        Game_RunFrame();
        for (int block = 0; block < 6; block++) {
            short mixed[Ps2Host::kSoundBlockLength * 2] = {};
            Ps2Host::MixSound(mixed);
            middle = block == 3 ? mixed[0] : middle;
        }
    }
    return middle;
}

static bool IsNear(int played, int wanted) {
    if (std::abs(played - wanted) > 4) {
        std::fprintf(stderr, "%d isn't near %d\n", played, wanted);
        return false;
    }
    return true;
}

// What a sound of this level plays at. The game plays this kind of effect at 90 of 127.
static int Loud(int level) {
    return level * 0x1000 * 0x3F80 / 0x4000 * 90 / 127;
}

static bool IsLoaded(int bank) {
    return cSeData_IsAlive(cSnd_GetSeData(&D_005FEE00, bank)) == 1;
}

static bool WaitFor(int bank) {
    for (int i = 0; i < 60 && !IsLoaded(bank); i++) {
        Run(1);
    }
    return IsLoaded(bank);
}

static int Play(int bank, int number) {
    SndEntryParam effect;
    if (SdeIssTblGet(static_cast<short>(bank), static_cast<short>(number), &effect) != 0) {
        return 0;
    }
    return BuildSoundNode_374DF8(&effect, 0);
}

static void TestBanks() {
    CHECK(WaitFor(BANK_ROOM));
    const cSeData* first = cSnd_GetSeData(&D_005FEE00, BANK_FIRST);
    const cSeData* third = cSnd_GetSeData(&D_005FEE00, BANK_THIRD);
    const cSeData* room = cSnd_GetSeData(&D_005FEE00, BANK_ROOM);
    CHECK(IsLoaded(BANK_FIRST) && IsLoaded(BANK_THIRD));
    CHECK(first->f3C == 7 && room->f3C == D_007474A0.room);
    // Each has its own part of the sound processor's memory.
    CHECK(first->f1C == 0x5080 && third->f1C == first->f1C + first->buf->f2C);
    CHECK(room->f1C == 0x100000 + 0xC8000);
    const int levels[][3] = {{BANK_FIRST, 0, 1}, {BANK_FIRST, 1, 2}, {BANK_THIRD, 0, 3}, {BANK_ROOM, 0, -4}};
    for (const auto& [bank, number, level] : levels) {
        CHECK(Play(bank, number) != 0);
        CHECK(IsNear(Run(2), Loud(level)));
        func_00375050(0, 0);
        CHECK(Run(4) == 0);
    }
    CHECK(Play(BANK_ROOM, 1) == 0 && Play(1, 0) == 0);
}

// Another bank takes the place of one that's let go, even while it plays.
static void TestReplace() {
    CHECK(Play(BANK_ROOM, 0) != 0);
    CHECK(IsNear(Run(2), Loud(-4)));
    func_00375050(0, 0);
    const int address = cSnd_GetSeData(&D_005FEE00, BANK_ROOM)->f1C;
    cSeData_Release(cSnd_GetSeData(&D_005FEE00, BANK_ROOM));
    CHECK(!IsLoaded(BANK_ROOM) && cSnd_SeIsLoaded(&D_005FEE00, BANK_ROOM) == 1);
    CHECK(cSnd_SeLoadNo(&D_005FEE00, BANK_ROOM, 0x100) == 1);
    CHECK(WaitFor(BANK_ROOM));
    CHECK(cSnd_GetSeData(&D_005FEE00, BANK_ROOM)->f1C == address);
    CHECK(Play(BANK_ROOM, 0) != 0 && IsNear(Run(2), Loud(5)));
    func_00375050(0, 0);
    Run(4);
}

// The sound processor's memory: blocks in a row, and gaps that are used again.
static void TestMemory() {
    static cSndMemHeap heap, part;
    cSndMemHeap_OpenRoot(&heap, 0x1000, 0x400);
    const int a = cSndMemHeap_Alloc(&heap, 0x100), b = cSndMemHeap_Alloc(&heap, 0xF1),
              c = cSndMemHeap_Alloc(&heap, 0x100);
    CHECK(a == 0x1000 && b == 0x1100 && c == 0x1200);
    CHECK(cSndMemHeap_Alloc(&heap, 0x101) == 0);
    cSndMemHeap_Free(&heap, b);
    CHECK(cSndMemHeap_Alloc(&heap, 0x80) != 0 && cSndMemHeap_Alloc(&heap, 0x80) != 0);
    CHECK(cSndMemHeap_Alloc(&heap, 0x100) != 0);
    CHECK(cSndMemHeap_Alloc(&heap, 0x10) == 0);
    cSndMemHeap_Free(&heap, a);
    cSndMemHeap_OpenSub(&part, &heap, 0x100);
    CHECK(part.base == a && cSndMemHeap_Alloc(&part, 0x40) == a);
    cSndMemHeap_Close(&part);
    CHECK(cSndMemHeap_Alloc(&part, 0x10) == 0 && cSndMemHeap_Alloc(&heap, 0x100) == a);
}

static void TestRestart() {
    CHECK(Play(BANK_FIRST, 0) != 0 && IsNear(Run(2), Loud(1)));
    D_007474A0.flags |= 0x8000;
    CHECK(Run(3) == 0);
    CHECK(WaitFor(BANK_FIRST) && WaitFor(BANK_ROOM));
    CHECK(Play(BANK_FIRST, 0) != 0 && IsNear(Run(2), Loud(1)));
}

int main(int, char**) {
    D_003C1180 = 64;
    D_003C118C = 32;
    Ps2Host::SkipWaits(true);
    MakeFolder();
    const Bytes first = MakeBank(7, {{0, 0, 0}, {1, 1, 1}}, {{1, 1, true}, {2, 1, true}});
    const Bytes third = MakeBank(8, {{0, 0, 3}}, {{3, 100, true}});
    const Bytes room = MakeBank(9, {{0, 24, 25}}, {{-4, 3, true}});
    const Bytes anyRoom = MakeBank(10, {{0, 24, 25}}, {{5, 200, true}});
    OpenGame({{kFirst, first}, {kThird, third}, {kRoom, room}, {kAnyRoom, anyRoom}});
    TestBanks();
    TestReplace();
    TestMemory();
    TestRestart();
    CloseGame();

    // A room without a bank gets the one for any room.
    OpenGame({{kAnyRoom, anyRoom}});
    CHECK(WaitFor(BANK_ROOM) && !IsLoaded(BANK_FIRST) && !IsLoaded(BANK_THIRD));
    CHECK(Play(BANK_ROOM, 0) != 0 && IsNear(Run(2), Loud(5)));
    CloseGame();

    // The game goes on without a bank that it can't use: one that isn't a bank, has another
    // version, or doesn't fit in the sound processor's memory.
    Bytes other = first, large = first;
    other[7] = 0x40;
    Put32(&large, 0x2C, 0x100000);
    for (const Bytes& bad : {Pattern(300, 1), other, large}) {
        OpenGame({{kFirst, bad}, {kThird, third}, {kRoom, bad}});
        CHECK(WaitFor(BANK_THIRD));
        CHECK(Run(30) == 0 && !IsLoaded(BANK_FIRST) && !IsLoaded(BANK_ROOM));
        CHECK(Play(BANK_THIRD, 0) != 0 && IsNear(Run(2), Loud(3)));
        CloseGame();
    }
    return Finish();
}
