// Runs the PS2 kernel's threads, the game's task manager, and the game's main
// loop on a small made-up game, without a window.
#include <string>
#include <vector>

#include <SDL3/SDL_main.h>

#include "game/game.h"
#include "bindings/kernel.h"
#include "bindings/system.h"
#include "made_up_game.h"
#include "chainyanker/input.h"
#include "chainyanker/time.h"
#include "chainyanker/video.h"
#include "copy/copy.h"
#include "virtual_gamepad.h"

#include "game/decomp.h"

extern "C" {
#include "game/data.h"
#include "game/file_table.h"
#include "game/pad.h"
#include "godhand/cScenario.h"
#include "godhand/cTaskManager.h"
#include "godhand/gameWork.h"
#include "godhand/heapArena.h"

void func_0030ECF8(int keep);
void EntTable_init(void* manager, int count, int stackSize, int firstPriority);
void TaskPool_runAll(void* manager);
void* func_002D50C0(void* manager);
int func_002D5580(cTaskManager* manager, void* entry, void* arg, int slot);
void cTaskManager_runAllMatching(cTaskManager* manager);
void cTaskManager_runTasksWithWait(cTaskManager* manager);
void cTaskPool_killAll(void* manager);
void cTaskWork_kill(cTaskWork* task);
unsigned int func_0030F348(void);
void func_0031CEB8(void);
void func_0030B090(void);
void cScenario_sleepFrames(unsigned short frames);
extern void* D_00752C38[];
extern unsigned int D_00754250[];
}

using Log = std::vector<int>;

// The kernel.

static Log sLog;
static int sSema;

static int NewThread(void (*entry)(void*), int priority, void* arg) {
    Ps2ThreadParam param = {};
    param.entry = reinterpret_cast<void*>(entry);
    param.initPriority = priority;
    const int tid = CreateThread(&param);
    StartThread(tid, arg);
    return tid;
}

static void WaitTwice(void* number) {
    for (int i = 0; i < 2; i++) {
        WaitSema(sSema);
        sLog.push_back(*static_cast<int*>(number) + i);
    }
    ExitDeleteThread();
}

static void SleepTwice(void*) {
    for (int i = 0; i < 2; i++) {
        SleepThread();
        sLog.push_back(i);
    }
    // A thread that returns ends itself.
}

static void TestKernel() {
    int numbers[] = {10, 20, 30};
    Ps2SemaParam param = {};
    param.maxCount = 1;
    sSema = CreateSema(&param);
    const int gate = CreateSema(&param);
    CHECK(sSema >= 0 && gate >= 0 && gate != sSema);

    // The main thread has the highest priority, so the others only run when it
    // waits.
    NewThread(WaitTwice, 40, &numbers[0]);
    NewThread(WaitTwice, 30, &numbers[1]);
    const int last = NewThread(WaitTwice, 30, &numbers[2]);
    CHECK(sLog.empty());
    CHECK(Ps2_ThreadCount() == 3);
    CHECK(WaitSema(gate) == -1); // logs that every thread is waiting

    // They wait in the order they asked: by priority, then by age.
    for (int i = 0; i < 3; i++) {
        SignalSema(sSema);
    }
    WaitSema(gate);
    CHECK((sLog == Log{20, 30, 10}));

    // A thread that's waiting can be ended.
    CHECK(DeleteThread(last) == -1);
    CHECK(TerminateThread(last) == last);
    CHECK(DeleteThread(last) == last);
    CHECK(Ps2_ThreadCount() == 2);
    sLog.clear();
    SignalSema(sSema);
    WaitSema(gate);
    SignalSema(sSema);
    WaitSema(gate);
    CHECK((sLog == Log{21, 11}));
    CHECK(Ps2_ThreadCount() == 0);

    // A semaphore counts up to its maximum.
    CHECK(SignalSema(sSema) == sSema);
    CHECK(SignalSema(sSema) == -1);
    CHECK(WaitSema(sSema) == sSema);

    // A call to WakeupThread counts even before the thread sleeps.
    sLog.clear();
    const int sleeper = NewThread(SleepTwice, 30, nullptr);
    WakeupThread(sleeper);
    WaitSema(gate);
    CHECK((sLog == Log{0}));
    WakeupThread(sleeper);
    WaitSema(gate);
    CHECK((sLog == Log{0, 1}));
    CHECK(Ps2_ThreadCount() == 0);
    CHECK(WakeupThread(sleeper) == -1);

    NewThread(SleepTwice, 30, nullptr);
    Ps2_StopThreads();
    CHECK(Ps2_ThreadCount() == 0);
    CHECK(SignalSema(sSema) == -1);
}

// The task manager.

enum { SLOTS = 4 };

static cTaskManager sTasks;
static int sRuns[SLOTS];

static cTaskWork* Task(cTaskManager* manager, int slot) {
    return reinterpret_cast<cTaskWork*>(manager->works) + slot;
}

static void CountFrames() {
    for (;;) {
        sRuns[sTasks.curNo]++;
        cTaskWork_sleep(sTasks.cur, 1);
    }
}

static void CountEveryThird() {
    for (;;) {
        sRuns[sTasks.curNo]++;
        cTaskWork_sleep(sTasks.cur, 3);
    }
}

static void EndAfterTwo() {
    sRuns[sTasks.curNo]++;
    cTaskWork_sleep(sTasks.cur, 1);
    sRuns[sTasks.curNo]++;
}

static void EndItself() {
    sRuns[sTasks.curNo]++;
    cTaskWork_exit(sTasks.cur);
    sRuns[sTasks.curNo] = -1000; // not reached
}

static void AddTo(void* number) {
    ++*static_cast<int*>(number);
}

static void StartAnother() {
    cTaskManager_execute(&sTasks, CountFrames, 3);
}

static void SetUpTasks() {
    Ps2_StopThreads();
    func_0030ECF8(0);
    func_002D50C0(&sTasks);
    EntTable_init(&sTasks, SLOTS, 0x3000, 0x20);
    TaskPool_runAll(&sTasks);
    std::memset(sRuns, 0, sizeof(sRuns));
}

static void RunTasks(int frames) {
    for (int i = 0; i < frames; i++) {
        cTaskManager_runAllMatching(&sTasks);
        CHECK(sTasks.cur == nullptr && sTasks.curNo == TASKMGR_NONE);
    }
}

static void TestTasks() {
    SetUpTasks();
    for (int i = 0; i < SLOTS; i++) {
        CHECK(Task(&sTasks, i)->tid == TASKWORK_NO_THREAD);
        CHECK(Task(&sTasks, i)->unk10 != nullptr);
    }

    // A task starts when the manager next runs, then runs once per frame.
    CHECK(cTaskManager_execute(&sTasks, CountFrames, 0) == 0);
    CHECK(cTaskManager_execute(&sTasks, CountFrames, 0) == TASKMGR_NONE); // taken
    CHECK(sRuns[0] == 0 && Ps2_ThreadCount() == 0);
    CHECK(cTaskManager_execute(&sTasks, CountEveryThird, 2) == 2);
    CHECK(cTaskManager_execute(&sTasks, EndAfterTwo, -1) == 1); // the first free slot
    RunTasks(7);
    CHECK(sRuns[0] == 7 && sRuns[2] == 3 && sRuns[1] == 2);

    // The one that ended is gone, and its slot can be used again.
    CHECK(Ps2_ThreadCount() == 2);
    CHECK(Task(&sTasks, 1)->running == 0 && Task(&sTasks, 1)->tid == TASKWORK_NO_THREAD);
    int number = 0; // on the stack, so its address doesn't fit in 32 bits
    CHECK(func_002D5580(&sTasks, reinterpret_cast<void*>(AddTo), &number, -1) == 1);
    CHECK(cTaskManager_execute(&sTasks, EndItself, -1) == 3);
    CHECK(cTaskManager_execute(&sTasks, EndItself, -1) == TASKMGR_NONE); // full
    CHECK(cTaskManager_execute(&sTasks, EndItself, SLOTS) == TASKMGR_NONE);
    RunTasks(3);
    CHECK(number == 1 && sRuns[3] == 1);
    CHECK(Ps2_ThreadCount() == 2);

    // A killed task doesn't run again, and the others do.
    cTaskWork_kill(Task(&sTasks, 0));
    CHECK(Task(&sTasks, 0)->running == 0 && Ps2_ThreadCount() == 1);
    RunTasks(6);
    CHECK(sRuns[0] == 10 && sRuns[2] == 6);
    cTaskPool_killAll(&sTasks);
    CHECK(Ps2_ThreadCount() == 0);
    RunTasks(3);
    CHECK(sRuns[2] == 6);

    // A task that another one starts gets its attributes. It runs in the same
    // frame if its slot comes later.
    std::memset(sRuns, 0, sizeof(sRuns));
    CHECK(cTaskManager_execute(&sTasks, StartAnother, 1) == 1);
    Task(&sTasks, 1)->attr = 2;
    RunTasks(1);
    CHECK(Task(&sTasks, 3)->attr == 2 && sRuns[3] == 1);

    // The manager's flags leave out tasks without an attribute.
    Task(&sTasks, 0)->attr = 1;
    CHECK(cTaskManager_execute(&sTasks, CountFrames, 0) == 0);
    sTasks.flags = 1;
    RunTasks(2);
    CHECK(sRuns[0] == 2 && sRuns[3] == 1);
    sTasks.flags = 2;
    RunTasks(2);
    CHECK(sRuns[0] == 2 && sRuns[3] == 3);
    sTasks.flags = 0;
    Ps2_StopThreads();
}

// Script tasks have a manager of their own, which a task of the game runs. One
// that sleeps makes that task sleep for as long.

static void RunScripts() {
    for (;;) {
        cTaskManager_runTasksWithWait(&D_003C2F84->task);
        cTaskWork_sleep(D_00752C00.cur, 1);
    }
}

static void Script() {
    sLog.push_back(D_007474A0.frame);
    cScenario_sleepFrames(5);
    sLog.push_back(D_007474A0.frame);
}

// The whole loop.

// The second is a table of data, which starts with how many entries it has: 0.
static const Bytes sFiles[] = {Pattern(300, 1), Bytes(400), Pattern(500, 3), Pattern(600, 4), Pattern(700, 5)};

static Bytes GameList(const Bytes& font) {
    const auto size = [](const Bytes& file) { return static_cast<uint32_t>(file.size()); };
    return MakeListOf({{StartupFile(2), size(sFiles[0])},
                       {StartupFile(4), size(sFiles[1])},
                       {StartupFile(1), size(sFiles[2])},
                       {ObjectFile(0x100), size(sFiles[3])},
                       {ObjectFile(kObject), size(sFiles[4])},
                       {kFont, size(font)}});
}

static bool Holds(const void* data, const Bytes& file) {
    return data != nullptr && std::memcmp(data, file.data(), file.size()) == 0;
}

static void RunFrames(int count) {
    for (int i = 0; i < count; i++) {
        Game_RunFrame();
    }
}

constexpr int kRestart = HELD_L1 | HELD_L2 | HELD_R1 | HELD_R2 | HELD_SELECT | HELD_START;

static void TestLoop() {
    CHECK(Game_Start());
    CHECK(D_007474A0.frame == 0 && D_007474A0.unk569 == 2);
    CHECK(Task(&D_00752C00, 3)->running != 0); // the startup's task

    // It loads its files, then starts the next tasks: one that runs the game, and
    // one that loads more files and ends.
    RunFrames(5);
    CHECK(D_007474A0.frame == 5);
    RunFrames(95);
    CHECK(D_007474A0.frame == 100);
    CHECK(Holds(D_007474A0.sysData, sFiles[0]));
    CHECK(Holds(D_007474A0.langData, sFiles[1]));
    CHECK(Holds(D_007474A0.effData, sFiles[2]));
    CHECK(Holds(D_00752C38[0], sFiles[3]));
    CHECK(Holds(D_00752C38[kObjectPlace], sFiles[4]));
    CHECK((D_007474A0.flags & 0x90400) == 0x90400); // each part of the startup is done
    CHECK((D_007474A0.flags & 0x4000) == 0);
    const cTaskWork* game = Task(&D_00752C00, 0);
    CHECK(game->running == 0x7F || game->running == 1);
    CHECK(Ps2_ThreadCount() == 1);
    for (int i = 1; i < 4; i++) {
        CHECK(Task(&D_00752C00, i)->running == 0);
    }

    sLog.clear();
    CHECK(cTaskManager_execute(&D_00752C00, RunScripts, 1) == 1);
    CHECK(cTaskManager_execute(&D_003C2F84->task, Script, -1) == 0);
    RunFrames(10);
    CHECK((sLog == Log{101, 106}));

    // Holding the buttons for 15 frames asks for a restart once.
    int* held = reinterpret_cast<int*>(&D_007474A0);
    *held = kRestart;
    func_0030B090();
    CHECK((D_007474A0.flags & 0x8000) == 0); // not allowed
    D_007474A0.flags59C |= 0x100000;
    for (int i = 0; i < 14; i++) {
        func_0030B090();
    }
    CHECK((D_007474A0.flags & 0x8000) == 0);
    func_0030B090();
    CHECK((D_007474A0.flags & 0x8000) != 0);

    // The next frame ends every task and starts new ones. The files stay.
    RunFrames(1);
    CHECK((D_007474A0.flags & 0x8000) == 0);
    CHECK(Ps2_ThreadCount() == 0);
    CHECK(game->running == 2 && Task(&D_00752C00, 3)->running == 2);
    RunFrames(20);
    CHECK(Ps2_ThreadCount() == 1 && game->running != 0);
    CHECK(Holds(D_007474A0.sysData, sFiles[0]));
    *held = kRestart; // the frames read the pads, which aren't there
    D_007474A0.flags59C |= 0x100000;
    for (int i = 0; i < 20; i++) {
        func_0030B090();
    }
    CHECK((D_007474A0.flags & 0x8000) == 0); // the buttons are still held
    *held = 0;

    Game_Stop();
    CHECK(Ps2_ThreadCount() == 0);
}

// The window shows the debug font once the game has started. The image is 2 by 1, so
// each half of the window has a colour.
static void TestFirstImage() {
    ChainYanker::RunHeadless();
    CHECK(ChainYanker::OpenWindow("Test"));
    CHECK(Game_Start());
    RunFrames(3);
    CHECK(ChainYanker::UpdateWindow());
    const std::string path = (sFolder / "window.png").string();
    CHECK(ChainYanker::SaveWindowImage(path.c_str()));
    SDL_Surface* window = SDL_LoadPNG(path.c_str());
    CHECK(window != nullptr);
    if (window != nullptr) {
        Uint8 r, g, b;
        CHECK(SDL_ReadSurfacePixel(window, window->w / 4, window->h / 2, &r, &g, &b, nullptr));
        CHECK(r == 0x33 && g == 0x22 && b == 0x11);
        CHECK(SDL_ReadSurfacePixel(window, window->w * 3 / 4, window->h / 2, &r, &g, &b, nullptr));
        CHECK(r == 0x66 && g == 0x55 && b == 0x44);
        SDL_DestroySurface(window);
    }
    Game_Stop();
    ChainYanker::CloseWindow();
}

// A frame reads the pads before it runs the tasks, so a task sees each press once.
static int sStartPresses;

static void CountStart() {
    for (;;) {
        sStartPresses += (D_007474A0.trg & PadBits(HELD_START)) != 0;
        cScenario_sleepFrames(1);
    }
}

static void TestInput() {
    IgnoreRealGamepads();
    ChainYanker::RunHeadless();
    CHECK(ChainYanker::OpenWindow("Test") && ChainYanker::OpenInput());
    SDL_Joystick* joystick = AttachGamepad();
    ReleaseTriggers(joystick);
    CHECK(Game_Start());
    RunFrames(40); // the startup clears the script tasks
    CHECK(cTaskManager_execute(&D_00752C00, RunScripts, 1) == 1);
    CHECK(cTaskManager_execute(&D_003C2F84->task, CountStart, -1) == 0);
    for (int frame = 0; frame < 40; frame++) {
        // Held in frames 15 to 19 and 30 to 34.
        SDL_SetJoystickVirtualButton(joystick, SDL_GAMEPAD_BUTTON_START, frame % 15 < 5 && frame >= 15);
        CHECK(ChainYanker::UpdateWindow());
        Game_RunFrame();
    }
    CHECK(sStartPresses == 2);
    Game_Stop();
    Detach(joystick);
    ChainYanker::CloseInput();
    ChainYanker::CloseWindow();
}

static double SecondsFor(int frames) {
    Game_RunFrame();
    const Uint64 start = SDL_GetTicksNS();
    RunFrames(frames);
    return static_cast<double>(SDL_GetTicksNS() - start) / SDL_NS_PER_SECOND;
}

// Frames are 2 vertical blanks apart, or 1 if the game asks for it.
static void TestFrameRate() {
    ChainYanker::SkipWaits(false);
    CHECK(Game_Start());
    for (const int vblanks : {2, 1}) {
        D_007474A0.unk569 = static_cast<unsigned char>(vblanks);
        const double least = (30 * vblanks - 1.5) * 1001 / 60000;
        double seconds = SecondsFor(30);
        // If the computer is busy just before the clock starts, the frames that make up
        // for it are short. That doesn't happen every time.
        for (int i = 0; i < 4 && seconds <= least; i++) {
            seconds = SecondsFor(30);
        }
        CHECK(seconds > least);
        CHECK(seconds < 5);
    }
    Game_Stop();
}

// The game's random numbers are a Mersenne Twister's.
static void TestRandom() {
    CHECK(Game_LoadData());
    func_0031CEB8();
    std::mt19937 expected(D_00754250[0]); // the seed
    for (int i = 0; i < 2000; i++) {
        CHECK(func_0030F348() == expected());
    }
}

int main(int, char**) {
    ChainYanker::SkipWaits(true);
    TestKernel();
    TestTasks();

    MakeFolder();
    Bytes palette(64);
    Put32(&palette, 4, 0x80112233);
    Put32(&palette, 8, 0x80445566);
    const Bytes font = MakeImage(4, 2, 1, {0x21}, palette);
    Save("_DATA.AFS", MakeAfs({sFiles[0], sFiles[1], sFiles[2], sFiles[3], sFiles[4], font}));
    Save("GODHAND.FST", GameList(font));
    Save("SLUS_215.03", MakeGameProgram());
    std::string error;
    CHECK(Copy::OpenGame(sFolder.string(), &error));
    TestRandom();
    TestLoop();
    TestFirstImage();
    TestInput();
    TestFrameRate();
    Copy::CloseGame();
    CHECK(!Game_Start()); // no files
    return Finish();
}
