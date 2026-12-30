// The PS2's kernel. The library's threads and semaphores do the work.
#include "ps2host/os.h"

#include <map>

// bindings/kernel.h gives StartThread another name.
static bool StartNow(int thread, void* argument) {
    return Ps2Host::StartThread(thread, argument);
}

#include "bindings/kernel.h"
#include "bindings/system.h"
#include "ps2/kernel.h"
#include "ps2host/memory.h"

using namespace Ps2Host;

// What a thread runs. Its function, its stack and the argument are addresses.
struct ThreadStart {
    unsigned int entry, stack;
    int stackSize;
    unsigned int argument;
};
static std::map<int, ThreadStart> sThreads;

static void Run(void* argument) {
    const ThreadStart start = *static_cast<const ThreadStart*>(argument);
    SetStack(start.stack, static_cast<unsigned int>(start.stackSize));
    reinterpret_cast<void (*)(unsigned int)>(Ps2Host_GetFunction(start.entry))(start.argument);
}

int AddIntcHandler(int a, void* b, int c) {
    STAND_IN(AddIntcHandler, ARG(a), ARG(b), ARG(c));
    return -1;
}

int CreateThread(ThreadParam* param) {
    const auto* wanted = reinterpret_cast<const Ps2ThreadParam*>(param);
    const int thread = NewThread(Run, wanted->initPriority);
    sThreads[thread] = {wanted->entry, wanted->stack, wanted->stackSize, 0};
    return thread;
}

int DeleteThread(int tid) {
    return Ps2Host::DeleteThread(tid) ? tid : -1;
}

void ExitDeleteThread(void) {
    ExitThread();
}

int TerminateThread(int tid) {
    return StopThread(tid) ? tid : -1;
}

int ChangeThreadPriority(int tid, int prio) {
    int previous;
    return SetThreadPriority(tid, prio, &previous) ? previous : -1;
}

int SleepThread(void) {
    return Ps2Host::SleepThread() ? 0 : -1;
}

int WakeupThread(int tid) {
    return WakeThread(tid) ? tid : -1;
}

int CreateSema(SemaParam* param) {
    const auto* wanted = reinterpret_cast<const Ps2SemaParam*>(param);
    return NewSemaphore(wanted->initCount, wanted->maxCount);
}

int SignalSema(int sema) {
    return SignalSemaphore(sema) ? sema : -1;
}

int WaitSema(int id) {
    return WaitSemaphore(id) ? id : -1;
}

int Ps2_ThreadCount(void) {
    return GetThreadCount();
}

void Ps2_StopThreads(void) {
    StopThreads();
}

void FlushCache(int op) {
    STAND_IN(FlushCache, ARG(op));
}

void iFlushCache(int op) {
    STAND_IN(iFlushCache, ARG(op));
}

// Writes what the processor's cache has of this memory back, for the DMA controller to read.
// Here, both see the same memory.
void func_003B0640(void* start, void* end) {
}

int EnableIntc(int cause) {
    STAND_IN(EnableIntc, ARG(cause));
    return 0;
}

int StartThread(int tid, void* arg) {
    const auto start = sThreads.find(tid);
    if (start == sThreads.end()) {
        return -1;
    }
    start->second.argument = AddressOf(arg);
    return StartNow(tid, &start->second) ? tid : -1;
}

void scePrintf(const char* fmt, ...) {
    STAND_IN(scePrintf, ARG(fmt));
}

void _InitSys(void) {
    STAND_IN(_InitSys);
}

void Exit(int obj) {
    STAND_IN(Exit, ARG(obj));
}
