#include "game/outside.h"

#include <stddef.h>

#include <SDL3/SDL_log.h>

#include "godhand/cTaskManager.h"

Outside D_003BD930, D_004664A0, D_00585038, D_00586C00, D_005E6900, D_005E79D0, D_005E80E0, D_005E8140, D_005E8640,
    D_005FEE00, D_00747470, D_00754C80;
Outside* D_003C2558;

/* Logs a function's name the first time it's called. */
#define LEFT_OUT(name)                                                                                                 \
    do {                                                                                                               \
        static int called;                                                                                             \
        if (!called) {                                                                                                 \
            called = 1;                                                                                                \
            SDL_Log("Not in the port yet: %s", #name);                                                                 \
        }                                                                                                              \
    } while (0)

/* The id manager, which cIDManager_systemInit would set up. */
static Outside sIds;
static Outside* sCurrentIds;
Outside* D_003C2388 = &sIds;
Outside** D_003C2384 = &sCurrentIds;

/* Names and messages that are only passed on. */
char D_0044C048[1], D_0044C068[1], D_004504D8[1], D_00450518[1], D_00450530[1], cEvent_nullStr00[1];

#define NOTHING(name, parameters)                                                                                      \
    void name parameters {                                                                                             \
        LEFT_OUT(name);                                                                                                \
    }

/* Returns 0: idle, done or none. */
#define ZERO(name, parameters)                                                                                         \
    int name parameters {                                                                                              \
        LEFT_OUT(name);                                                                                                \
        return 0;                                                                                                      \
    }

/* Graphics */
NOTHING(func_0030D258, (void))                /* load the first image */
NOTHING(Tramp_func_0015B0C0_0015B0A0, (void)) /* choose a packet buffer */
NOTHING(func_0030CB30, (void))                /* set up the display buffers */
NOTHING(func_0030CF10, (void))                /* set up the textures to draw into */
NOTHING(func_0030CAA0, (void))                /* swap the display buffers */
NOTHING(func_0031A0E8, (void* packets))       /* allocate the packets */
NOTHING(func_0031A338, (void* packets))       /* link the packets of the next frame */
NOTHING(func_0031A538, (void* packets))       /* send the packets */
NOTHING(func_00150AA8, (void* debug))         /* debug text */
NOTHING(func_00307388, (void* fade))          /* fade the screen */
NOTHING(func_003077B0, (void* fade))

/* The I/O processor and its modules */
NOTHING(func_002BE028, (void* owner))             /* restart it */
NOTHING(FileLoader_readWholeFile, (void* loader)) /* read the module archive */
ZERO(func_002BE240, (void* loader, char* path, int size, int data))
NOTHING(func_002BE4E8, (void* loader)) /* free the archive */
NOTHING(func_0030D1F8, (void))         /* start timer 0 */

/* Pads */
NOTHING(func_0031A718, (void* pads)) /* open both */
NOTHING(func_002BE200, (void* pads)) /* read both */
NOTHING(func_002BDBD0, (void* vibration))

/* Sound */
NOTHING(func_002C9D20, (void* sound))
NOTHING(cSnd_LoadStartupBanks, (void* sound))
NOTHING(cSnd_update, (void* sound))

/* Movies: none is ever playing */
NOTHING(MoviePool_init, (void* movie))
ZERO(cMovie_Start, (void* movie, int id, int arg))
ZERO(cMovie_GetStatus, (void* movie, unsigned int handle))
NOTHING(cMovie_Stop, (void* movie, unsigned int handle))
NOTHING(func_002B4A50, (void* movie))
NOTHING(func_002B4BC0, (void* movie))

/* Modules that the game loads, of which the memory card's is the first */
NOTHING(func_002BE6E8, (void* modules))
NOTHING(SlotIds_sendSetup, (void* card))
NOTHING(cMc_DllLoad, (void* card, int pump))
NOTHING(cMc_DllRelease, (void* card))
NOTHING(func_0, (void* unused)) /* the module's own function */

/* Fonts, menus and messages */
NOTHING(func_002A4970, (void* font))
NOTHING(cMenu_loadDataTables, (void* menu))
NOTHING(cIDManager_systemInit, (void* ids, unsigned int* data))
NOTHING(func_00299348, (void* messages))
NOTHING(func_0015FD98, (void* display))
NOTHING(ClearWordPair_201AD0, (void* pair))
NOTHING(Obj0000_Clear_Bytes_D_003C2554_D_003C2555_2B6598, (void* unused))
NOTHING(func_003A6A20, (const char* format, ...)) /* print */

/* The task that runs the title screen, the menus and the levels. This one only
 * waits, one frame at a time. */
void func_002A5998(void) {
    LEFT_OUT(func_002A5998);
    for (;;) {
        cTaskWork_sleep(D_00752C00.cur, 1);
    }
}
