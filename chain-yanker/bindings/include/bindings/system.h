/* What the bindings offer to the port itself, beyond the PS2's functions. */
#ifndef BINDINGS_SYSTEM_H
#define BINDINGS_SYSTEM_H

#include "ps2/kernel.h"

#ifdef __cplusplus
extern "C" {
#endif

/* Gets the PS2 ready: its memory, a stack there for the calling thread, and the list of its functions for the library's
 * record of calls. Returns 0, after logging why, if it can't. Code that scripts/translate.py translated needs
 * Ps2_AddTranslatedCode after this. */
int Ps2_Start(void);

/* The size of the main processor's memory, and with what the port needs after it. */
enum { PS2_GAME_SIZE = 32 << 20, PS2_MAIN_SIZE = 33 << 20 };

/* Write a line to the program's log. The first one takes a format with one %s. */
void Ps2_Log(const char* format, const char* text);
void Ps2_LogWarning(const char* text);
void Ps2_LogError(const char* text);

/* Logs that the game called a function that the port only has an empty version of. The program shows these lines with
 * --list-calls. */
void Ps2_LogLeftOut(const char* name);

/* Says that the game needs a function that the port doesn't have, and ends the program. */
void Ps2_StopFor(const char* name);

/* Ends every thread but the caller's, and deletes every semaphore. The caller
 * has to be the thread that first used the kernel. */
void Ps2_StopThreads(void);

/* Threads that exist, not counting the main one. */
int Ps2_ThreadCount(void);

/* How many vertical blanks sceGsSyncV has waited for. */
unsigned int Ps2_VblankCount(void);

#ifdef __cplusplus
}
#endif

#endif
