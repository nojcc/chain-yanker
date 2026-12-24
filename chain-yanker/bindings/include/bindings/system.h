/* What the bindings offer to the port itself, beyond the PS2's functions. */
#ifndef BINDINGS_SYSTEM_H
#define BINDINGS_SYSTEM_H

#include "ps2/kernel.h"

#ifdef __cplusplus
extern "C" {
#endif

/* Gives the library the list of the PS2 functions that the game calls. */
void Ps2_InstallFunctions(void);

/* Ends every thread but the caller's, and deletes every semaphore. The caller
 * has to be the thread that first used the kernel. */
void Ps2_StopThreads(void);

/* Threads that exist, not counting the main one. */
int Ps2_ThreadCount(void);

/* The GS's CSR register. Only bit 13, the field being shown, is kept up to date. */
const volatile unsigned long long* Ps2_GsCsr(void);

/* Timer 0's counter, which nothing advances. */
extern volatile int Ps2_Timer0Count;

#ifdef __cplusplus
}
#endif

#endif
