#ifndef BINDINGS_KERNEL_H
#define BINDINGS_KERNEL_H

#include "bindings/stand_in.h"

PS2_BEGIN_DECLS

PS2_UNCONFIRMED int AddIntcHandler(int a, void* b, int c);
PS2_UNCONFIRMED int CreateThread(void* a0);
PS2_UNCONFIRMED int DeleteThread(int tid);
void ExitDeleteThread(void);
PS2_UNCONFIRMED int TerminateThread(int tid);
int ChangeThreadPriority(int tid, int prio);
PS2_UNCONFIRMED int SleepThread(void);
PS2_UNCONFIRMED int WakeupThread(int tid);
PS2_UNCONFIRMED int CreateSema(void* p);
PS2_UNCONFIRMED int SignalSema(int sema);
PS2_UNCONFIRMED int WaitSema(int id);
void FlushCache(int op);
void iFlushCache(int op);
PS2_UNCONFIRMED void func_003B0640(void* start, void* end);
#define EnableIntc func_003B0740
PS2_UNCONFIRMED int EnableIntc(int cause);
#define StartThread StartThread_3B0BA8
PS2_UNCONFIRMED void StartThread(int a0, void* a1);
#define scePrintf func_003B1F28
PS2_UNCONFIRMED void scePrintf(const char* fmt, ...);
PS2_UNCONFIRMED void _InitSys(void);
PS2_UNCONFIRMED void func_003B6820(int obj);

PS2_END_DECLS

#endif
