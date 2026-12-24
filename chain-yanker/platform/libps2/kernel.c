#include "libps2/kernel.h"

#include <stddef.h>

int AddIntcHandler(int a, void* b, int c) {
    STAND_IN(AddIntcHandler);
    return -1;
}

int CreateThread(void* a0) {
    STAND_IN(CreateThread);
    return -1;
}

int DeleteThread(int tid) {
    STAND_IN(DeleteThread);
    return -1;
}

void ExitDeleteThread(void) {
    STAND_IN(ExitDeleteThread);
}

int TerminateThread(int tid) {
    STAND_IN(TerminateThread);
    return -1;
}

int ChangeThreadPriority(int tid, int prio) {
    STAND_IN(ChangeThreadPriority);
    return -1;
}

int SleepThread(void) {
    STAND_IN(SleepThread);
    return -1;
}

int WakeupThread(int tid) {
    STAND_IN(WakeupThread);
    return -1;
}

int CreateSema(void* p) {
    STAND_IN(CreateSema);
    return -1;
}

int SignalSema(int sema) {
    STAND_IN(SignalSema);
    return -1;
}

int WaitSema(int id) {
    STAND_IN(WaitSema);
    return -1;
}

void FlushCache(int op) {
    STAND_IN(FlushCache);
}

void iFlushCache(int op) {
    STAND_IN(iFlushCache);
}

void func_003B0640(void* start, void* end) {
    STAND_IN(func_003B0640);
}

int EnableIntc(int cause) {
    STAND_IN(EnableIntc);
    return 0;
}

void StartThread(int a0, void* a1) {
    STAND_IN(StartThread);
}

void scePrintf(const char* fmt, ...) {
    STAND_IN(scePrintf);
}

void _InitSys(void) {
    STAND_IN(_InitSys);
}

void func_003B6820(void* obj) {
    STAND_IN(func_003B6820);
}
