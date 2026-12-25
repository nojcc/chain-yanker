// The PS2's kernel. The library's threads and semaphores do the work.
#include "ps2host/os.h"

// bindings/kernel.h gives StartThread another name.
static bool StartNow(int thread, void* argument) {
    return Ps2Host::StartThread(thread, argument);
}

#include "bindings/kernel.h"
#include "bindings/system.h"
#include "ps2/kernel.h"

using namespace Ps2Host;

int AddIntcHandler(int a, void* b, int c) {
    STAND_IN(AddIntcHandler, ARG(a), ARG(b), ARG(c));
    return -1;
}

int CreateThread(void* a0) {
    const Ps2ThreadParam* param = static_cast<Ps2ThreadParam*>(a0);
    return NewThread(reinterpret_cast<ThreadEntry>(param->entry), param->initPriority);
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

int CreateSema(void* p) {
    const Ps2SemaParam* param = static_cast<Ps2SemaParam*>(p);
    return NewSemaphore(param->initCount, param->maxCount);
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

void StartThread(int a0, void* a1) {
    StartNow(a0, a1);
}

void scePrintf(const char* fmt, ...) {
    STAND_IN(scePrintf, ARG(fmt));
}

void _InitSys(void) {
    STAND_IN(_InitSys);
}

void func_003B6820(int obj) {
    STAND_IN(func_003B6820, ARG(obj));
}
