// Runs the PS2 kernel's threads and the game's task manager.
#include <algorithm>
#include <bit>
#include <cmath>
#include <string>
#include <vector>

#include <SDL3/SDL_main.h>

#include "bindings/kernel.h"
#include "bindings/system.h"
#include "game_memory.h"
#include "made_up_game.h"
#include "ps2host/time.h"
#include "copy/copy.h"

extern "C" {
#include "game/data.h"
#include "godhand/cScenario.h"
#include "godhand/cTaskManager.h"
#include "godhand/cTaskWork.h"
#include "godhand/gameWork.h"
#include "godhand/heapArena.h"

void func_0030ECF8(int keep);
void InitSubBufferPool_2C3280(Pointer<void> scenario);
void EntTable_init(Pointer<void> manager, int count, int stackSize, int firstPriority);
void TaskPool_runAll(Pointer<void> manager);
Ps2Host::Address<void> func_002D50C0(Pointer<void> manager);
int func_002D5580(Pointer<cTaskManager> manager, Pointer<void(Pointer<int>)> entry, unsigned argument, int slot);
void cTaskManager_runAllMatching(Pointer<cTaskManager> manager);
void cTaskManager_runTasksWithWait(Pointer<cTaskManager> manager);
void cTaskPool_killAll(Pointer<void> manager);
void cTaskWork_kill(Pointer<cTaskWork> task);
unsigned int func_0030F348(void);
float Rand_nextFloat(void);
void func_0031CEB8(void);
void cScenario_sleepFrames(unsigned short frames);
}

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
    const int tid = CreateThread(reinterpret_cast<ThreadParam*>(&param));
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
    auto* const wanted = reinterpret_cast<SemaParam*>(&param);
    sSema = CreateSema(wanted);
    const int gate = CreateSema(wanted);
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

static void TestScripts() {
    func_002D50C0(&D_00752C00);
    func_002D50C0(&D_003C2F84->task);
    EntTable_init(&D_00752C00, SLOTS, 0x3000, 0x20);
    TaskPool_runAll(&D_00752C00);
    InitSubBufferPool_2C3280(D_003C2F84);
    sLog.clear();
    CHECK(Execute(&D_00752C00, RunScripts, 1) == 1);
    CHECK(Execute(&D_003C2F84->task, Script, -1) == 0);
    for (int i = 0; i < 10; i++) {
        D_007474A0.frame++;
        cTaskManager_runAllMatching(&D_00752C00);
    }
    CHECK((sLog == Log{1, 6}));
    Ps2_StopThreads();
}

// The game's random numbers are a Mersenne Twister's.
static void TestRandom() {
    func_0031CEB8();
    std::mt19937 expected(D_00754250); // the seed
    for (int i = 0; i < 2000; i++) {
        CHECK(func_0030F348() == expected());
    }
    // As a float, one is from 0 up to 1. The bits that don't fit are cut off.
    for (int i = 0; i < 2000; i++) {
        const unsigned int number = expected() >> 1;
        const int extra = std::max(std::bit_width(number) - 24, 0);
        CHECK(Rand_nextFloat() == std::ldexp(static_cast<float>(number >> extra << extra), -31));
    }
}

int main(int, char**) {
    if (!StartPs2()) {
        return 1;
    }
    Ps2Host::SkipWaits(true);
    TestKernel();

    MakeFolder();
    Save("_DATA.AFS", MakeAfs({}));
    Save("GODHAND.FST", MakeListOf({}));
    Save("SLUS_215.03", MakeGameProgram());
    std::string error;
    CHECK(Copy::OpenGame(sFolder.string(), &error) && Game_LoadData());
    func_0030ECF8(0);
    TestTasks();
    TestScripts();
    TestRandom();
    Copy::CloseGame();
    return Finish();
}
