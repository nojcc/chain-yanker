// Runs the PS2 kernel's threads, the game's task manager, and the game's main
// loop on a small made-up game, without a window.
#include <string>
#include <vector>

#include <SDL3/SDL_main.h>

#include "game_frame.h"
#include "bindings/kernel.h"
#include "bindings/system.h"
#include "game_memory.h"
#include "made_up_game.h"
#include "ps2host/input.h"
#include "ps2host/time.h"
#include "ps2host/video.h"
#include "copy/copy.h"
#include "virtual_gamepad.h"

extern "C" {
#include "game/data.h"
#include "game/file_table.h"
#include "game/pad.h"
#include "godhand/cScenario.h"
#include "godhand/cTaskManager.h"
#include "godhand/cTaskWork.h"
#include "godhand/gameWork.h"
#include "godhand/gsPacket.h"
#include "godhand/heapArena.h"

void func_0030ECF8(int keep);
void EntTable_init(Pointer<void> manager, int count, int stackSize, int firstPriority);
void TaskPool_runAll(Pointer<void> manager);
Ps2Host::Address<void> func_002D50C0(Pointer<void> manager);
int func_002D5580(Pointer<cTaskManager> manager, Pointer<void(Pointer<int>)> entry, unsigned argument, int slot);
void cTaskManager_runAllMatching(Pointer<cTaskManager> manager);
void cTaskManager_runTasksWithWait(Pointer<cTaskManager> manager);
void cTaskPool_killAll(Pointer<void> manager);
void cTaskWork_kill(Pointer<cTaskWork> task);
unsigned int func_0030F348(void);
void func_0031CEB8(void);
void func_0030B090(void);
void cScenario_sleepFrames(unsigned short frames);
}

static Pointer<void>* const D_00752C38 = &At<Pointer<void>>(0x00752C38);
static const unsigned int& D_00754250 = At<unsigned int>(0x00754250);

using Log = std::vector<int>;

// The kernel.

static Log sLog;
static int sSema;

static int NewThread(void (*entry)(Pointer<int>), int priority, int* arg) {
    Ps2ThreadParam param = {};
    param.entry = Share(entry).address;
    param.stackSize = 0x1000;
    param.stack = AddressOf(Make<char>(0x1000));
    param.initPriority = priority;
    const int tid = CreateThread(&param);
    StartThread(tid, arg);
    return tid;
}

static void WaitTwice(Pointer<int> number) {
    for (int i = 0; i < 2; i++) {
        WaitSema(sSema);
        sLog.push_back(*number + i);
    }
    ExitDeleteThread();
}

static void SleepTwice(Pointer<int>) {
    for (int i = 0; i < 2; i++) {
        SleepThread();
        sLog.push_back(i);
    }
    // A thread that returns ends itself.
}

static void TestKernel() {
    int* const numbers = Make<int>(3);
    for (int i = 0; i < 3; i++) {
        numbers[i] = 10 + i * 10;
    }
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

static cTaskManager& sTasks = *Make<cTaskManager>();
static int sRuns[SLOTS];

static cTaskWork* Task(cTaskManager* manager, int slot) {
    return static_cast<cTaskWork*>(manager->works) + slot;
}

static int Execute(cTaskManager* manager, void (*task)(), int slot) {
    return cTaskManager_execute(manager, Share(task), slot);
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

static void AddTo(Pointer<int> number) {
    ++*number;
}

static void StartAnother() {
    Execute(&sTasks, CountFrames, 3);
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
        unsigned int stack;
        std::memcpy(&stack, Task(&sTasks, i)->unk10, 4);
        CHECK(stack != 0);
    }

    // A task starts when the manager next runs, then runs once per frame.
    CHECK(Execute(&sTasks, CountFrames, 0) == 0);
    CHECK(Execute(&sTasks, CountFrames, 0) == TASKMGR_NONE); // taken
    CHECK(sRuns[0] == 0 && Ps2_ThreadCount() == 0);
    CHECK(Execute(&sTasks, CountEveryThird, 2) == 2);
    CHECK(Execute(&sTasks, EndAfterTwo, -1) == 1); // the first free slot
    RunTasks(7);
    CHECK(sRuns[0] == 7 && sRuns[2] == 3 && sRuns[1] == 2);

    // The one that ended is gone, and its slot can be used again.
    CHECK(Ps2_ThreadCount() == 2);
    CHECK(Task(&sTasks, 1)->running == 0 && Task(&sTasks, 1)->tid == TASKWORK_NO_THREAD);
    Local<int> number;
    CHECK(func_002D5580(&sTasks, Share(AddTo), AddressOf(number.Get()), -1) == 1);
    CHECK(Execute(&sTasks, EndItself, -1) == 3);
    CHECK(Execute(&sTasks, EndItself, -1) == TASKMGR_NONE); // full
    CHECK(Execute(&sTasks, EndItself, SLOTS) == TASKMGR_NONE);
    RunTasks(3);
    CHECK(*number == 1 && sRuns[3] == 1);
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
    CHECK(Execute(&sTasks, StartAnother, 1) == 1);
    Task(&sTasks, 1)->attr = 2;
    RunTasks(1);
    CHECK(Task(&sTasks, 3)->attr == 2 && sRuns[3] == 1);

    // The manager's flags leave out tasks without an attribute.
    Task(&sTasks, 0)->attr = 1;
    CHECK(Execute(&sTasks, CountFrames, 0) == 0);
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
        RunFrameWithoutRoom();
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
    CHECK(Execute(&D_00752C00, RunScripts, 1) == 1);
    CHECK(Execute(&D_003C2F84->task, Script, -1) == 0);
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
    Ps2Host::RunHeadless();
    CHECK(Ps2Host::OpenWindow("Test") && Ps2Host::OpenInput());
    SDL_Joystick* joystick = AttachGamepad();
    ReleaseTriggers(joystick);
    CHECK(Game_Start());
    RunFrames(40); // the startup clears the script tasks
    CHECK(Execute(&D_00752C00, RunScripts, 1) == 1);
    CHECK(Execute(&D_003C2F84->task, CountStart, -1) == 0);
    for (int frame = 0; frame < 40; frame++) {
        // Held in frames 15 to 19 and 30 to 34.
        SDL_SetJoystickVirtualButton(joystick, SDL_GAMEPAD_BUTTON_START, frame % 15 < 5 && frame >= 15);
        CHECK(Ps2Host::UpdateWindow());
        RunFrameWithoutRoom();
    }
    CHECK(sStartPresses == 2);
    Game_Stop();
    Detach(joystick);
    Ps2Host::CloseInput();
    Ps2Host::CloseWindow();
}

static double SecondsFor(int frames) {
    RunFrameWithoutRoom();
    const Uint64 start = SDL_GetTicksNS();
    RunFrames(frames);
    return static_cast<double>(SDL_GetTicksNS() - start) / SDL_NS_PER_SECOND;
}

// Frames are 2 vertical blanks apart, or 1 if the game asks for it.
static void TestFrameRate() {
    Ps2Host::SkipWaits(false);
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
    func_0031CEB8();
    std::mt19937 expected(D_00754250); // the seed
    for (int i = 0; i < 2000; i++) {
        CHECK(func_0030F348() == expected());
    }
}

int main(int, char**) {
    if (!StartPs2()) {
        return 1;
    }
    Ps2Host::SkipWaits(true);
    TestKernel();

    MakeFolder();
    const Bytes font = Pattern(100, 6); // not an image, so there is no text
    Save("_DATA.AFS", MakeAfs({sFiles[0], sFiles[1], sFiles[2], sFiles[3], sFiles[4], font}));
    Save("GODHAND.FST", GameList(font));
    // The size of the screen makes no difference here, and a small one is drawn quickly even with every memory access
    // checked.
    Save("SLUS_215.03", MakeGameProgram({ScreenSize(64, 32)}));
    std::string error;
    CHECK(Copy::OpenGame(sFolder.string(), &error) && Game_LoadData());
    TestTasks();
    TestRandom();
    TestLoop();
    TestInput();
    TestFrameRate();
    Copy::CloseGame();
    CHECK(!Game_Start()); // no files
    return Finish();
}
