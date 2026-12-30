#ifndef BINDINGS_KERNEL_H
#define BINDINGS_KERNEL_H

#include "bindings/stand_in.h"

PS2_BEGIN_DECLS

struct ThreadParam;
struct SemaParam;

PS2_UNCONFIRMED int AddIntcHandler(int a, void* b, int c);
int CreateThread(struct ThreadParam* param);
PS2_UNCONFIRMED int DeleteThread(int tid);
void ExitDeleteThread(void);
PS2_UNCONFIRMED int TerminateThread(int tid);
int ChangeThreadPriority(int tid, int prio);
PS2_UNCONFIRMED int SleepThread(void);
PS2_UNCONFIRMED int WakeupThread(int tid);
int CreateSema(struct SemaParam* param);
int SignalSema(int sema);
int WaitSema(int id);
void FlushCache(int op);
void iFlushCache(int op);
void func_003B0640(void* start, void* end);
#define EnableIntc func_003B0740
PS2_UNCONFIRMED int EnableIntc(int cause);
#define StartThread StartThread_3B0BA8
int StartThread(int tid, void* arg);
#define scePrintf func_003B1F28
void scePrintf(const char* fmt, ...);
PS2_UNCONFIRMED void _InitSys(void);
PS2_UNCONFIRMED void Exit(int obj);

PS2_END_DECLS

#endif
