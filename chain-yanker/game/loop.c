/* The game's main loop, and what starts it. The decompilation has no C for these
 * functions. On the PS2 func_0030AC40 never returns. Here it's split into
 * Game_Start and Game_RunFrame, so that the program can handle its window between
 * frames. */
#include "game/game.h"

#include "bindings/drawing.h"
#include "bindings/graphics.h"
#include "bindings/kernel.h"
#include "bindings/system.h"
#include "game/data.h"
#include "game/draw.h"
#include "game/fade.h"
#include "game/file_table.h"
#include "game/movie.h"
#include "game/outside.h"
#include "game/pad.h"
#include "game/sound.h"
#include "game/text.h"
#include "game/vibration.h"
#include "godhand/cDvd.h"
#include "godhand/cScenario.h"
#include "godhand/cTaskManager.h"
#include "godhand/gameWork.h"
#include "godhand/heapArena.h"
#include "ps2/libc.h"

/* Bits of the game work's flags. */
enum { FLAG_RESET_HELD = 0x1000, FLAG_LOADING = 0x4000, FLAG_RESET = 0x8000 };

/* flags59C: holding the buttons below restarts the game. The loop clears this
 * every frame, so it has to be set again after that. */
enum { FLAG_RESET_ALLOWED = 0x100000 };

/* L1, L2, R1, R2, Start and Select, as the first pad's word of held buttons has
 * them, and how many frames in a row they have to be held. */
enum { RESET_BUTTONS = 0x90F, RESET_FRAMES = 15 };

/* The words of the game work that the decompilation's struct leaves unnamed. */
#define PAD_HELD (*(int*)&D_007474A0.pad000[0])
#define FRAME_SCALE (*(float*)&D_007474A0.pad55C[0])      /* 0x55C */
#define FRAME_STEP (*(int*)&D_007474A0.pad55C[4])         /* 0x560 */
#define FRAMES_PER_SECOND D_007474A0.pad568               /* 0x568 */
#define VBLANKS_PER_FRAME D_007474A0.unk569               /* 0x569 */
#define VBLANKS_THIS_FRAME (*(int*)&D_007474A0.pad570[0]) /* 0x570 */
#define UNK588 (*(int*)&D_007474A0.pad588[0])             /* 0x588 */
#define RESET_COUNT (*(int*)&D_007474A0.pad5A0[0])        /* 0x5A0 */
#define FRAME_RANDOM (*(float*)&D_007474A0.pad601[3])     /* 0x604 */

/* How many vertical blanks there have been since the last frame. */
extern volatile unsigned int D_00753D80;

void cDvd_init(cDvd* self);
void cDvd_cancelAll(cDvd* self);
void func_0030F5F0(void);
int func_00150078(void);
int Forward149378_1492C8(void);
void Set_bg_mode(int mode, unsigned char r, unsigned char g, unsigned char b);
void func_0030B298(void);
void func_0030B698(void);
void func_0030B728(void);
void __main(void);
void func_0030E568(int initialize, int priority);
void func_0030ECF8(int keep);
void ClearActorList_2C32C0(void* scenario);
void* func_002D50C0(void* manager);
void cTaskManager_runAllMatching(cTaskManager* self);
void cTaskPool_killAll(void* manager);
int irand(void);
float fRand1_1(void);
unsigned int func_0030F348(void);

/* Constructors that take both numbers only to check them. */
void func_001FF780(int isStart, int priority);                 /* the list of loaded files */
void func_0028FF80(int isStart, int priority);                 /* the second one */
void func_002D9B70(int isStart, int priority);                 /* lights */
void func_003182D8(int isStart, int priority);                 /* the lists of objects */
void ForwardGlobalIfFlagSet_149550(int isStart, int priority); /* where meshes come from */
void func_00150608(int isStart, int priority);                 /* where bones come from */
void func_00139010(int isStart, int priority);                 /* the cameras */

/* The constructors of the game's global objects. Only the ones for objects that
 * the port has are here. */
void __do_global_ctors(void) {
    InitSlotTable_1FF800((int*)&D_00580D40);
    func_001FF780(1, 0xFFFF);
    func_0028FF80(1, 0xFFFF);
    func_002D50C0(&D_003C2F84->task);
    func_0030E568(1, 0xFFFF);
    func_002B5028(1, 0xFFFF);
    func_002D9B70(1, 0xFFFF);
    func_003182D8(1, 0xFFFF);
    ForwardGlobalIfFlagSet_149550(1, 0xFFFF);
    func_00150608(1, 0xFFFF);
    func_00139010(1, 0xFFFF);
}

/* Handles a vertical blank. The original also sends the packet that shows the last picture, and with PAL it starts
 * timer 0 again once a movie has begun. */
int func_0030B148(void) {
    D_00753D80++;
    if (!GameWork_isPal()) {
        func_002CA690(&D_005FEE00);
    }
    D_007474A0.field = (int)(Ps2_VblankCount() & 1);
    return 1;
}

/* A random number from 0 to 1. */
float func_0030F518(void) {
    return (float)(int)(func_0030F348() >> 1) * 0x1p-31f;
}

/* Asks for a restart once the buttons have been held long enough. */
void func_0030B090(void) {
    GameWork* work = &D_007474A0;
    if (!(work->flags59C & FLAG_RESET_ALLOWED) || (work->flags & FLAG_RESET)) {
        return;
    }
    if (work->flags & FLAG_LOADING) {
        RESET_COUNT = 0;
    }
    if ((PAD_HELD & RESET_BUTTONS) != RESET_BUTTONS) {
        work->flags &= ~FLAG_RESET_HELD;
        RESET_COUNT = 0;
        return;
    }
    RESET_COUNT++;
    if (RESET_COUNT >= RESET_FRAMES && !(work->flags & FLAG_RESET_HELD)) {
        work->flags |= FLAG_RESET | FLAG_RESET_HELD;
        RESET_COUNT = 0;
    }
}

/* Stops everything for a restart. The original also stops the parts of the game that the port doesn't have: modules,
 * events, collisions, hits and lights. */
void func_0030B420(void) {
    GameWork* work = &D_007474A0;
    sceGsSyncV(0);
    sceGsSyncV(0);
    /* The lists of a room's objects, before their heap is set up again */
    func_0030F5F0();
    func_00150078();
    Forward149378_1492C8();
    Set_bg_mode(1, 0, 0, 0);
    cTaskPool_killAll(&D_00752C00);
    cMovie_stopAllTracks(&D_005E79D0);
    while (!cMovie_isIdle(&D_005E79D0)) {
        sceGsSyncV(0);
    }
    func_002B4A30(&D_005E79D0);
    work->flags &= ~(0x2000000 | 0x8000000 | 0x80 | 0x8 | 0x2);
    classFADE_kill(&D_00747470);
    func_002CA040(&D_005FEE00);
    cDvd_cancelAll(&D_00583F20);
    sceGsSyncV(0);
    sceGsSyncV(0);
    func_002C9F58(&D_005FEE00);
    cDvd_init(&D_00583F20);
    MoviePool_init(&D_005E79D0);
    ClearActorList_2C32C0(D_003C2F84);
    func_0030ECF8(1);
    D_00753D80 = 0;
    sceGsSyncV(0);
    work->flags &= ~FLAG_RESET;
    UNK588 |= 0x800000;
    work->room = GAMEWORK_ROOM_NOPLAYER;
    RESET_COUNT = 0;
    func_002BE200(D_005E8140);
}

static void Restart(void) {
    func_0030B728();
    D_007474A0.field = sceGsSyncV(0);
}

/* The game uses what's in these without a check: effects, the system's data and the texts in English. */
static int HasStartupFiles(void) {
    static const int files[] = {1, 2, 4};
    int i;
    for (i = 0; i < 3; i++) {
        const char* name = D_003C3BC8[files[i]];
        if (!cDvd_FileExist(&D_00583F20, name)) {
            Ps2_Log("The copy of the game doesn't have %s, which the game can't start without", name);
            return 0;
        }
    }
    return 1;
}

int Game_Start(void) {
    if (!Game_LoadData()) {
        return 0;
    }
    __main();
    Game_PlaceChosenMovie();
    func_0030B298();
    if (D_00580D40.root == NULL || !HasStartupFiles()) {
        return 0;
    }
    func_0030B698();
    Restart();
    return 1;
}

/* Waits until it's time for the next frame, at a vertical blank. The game has a second version of this for PAL, which
 * it doesn't use at its usual settings and the port leaves out. */
static void WaitForFrame(void) {
    unsigned int vblanks;
    if (!(D_007474A0.flags5E4 & SYSFLAG_EVENT_RUNNING)) {
        VBLANKS_THIS_FRAME = VBLANKS_PER_FRAME;
    }
    vblanks = (unsigned int)VBLANKS_THIS_FRAME;
    do {
        sceGsSyncV(0);
    } while (D_00753D80 < vblanks);
    /* The original never shows a picture earlier than this. */
    if (D_00753D80 < VBLANKS_PER_FRAME) {
        sceGsSyncV(0);
    }
    if (VBLANKS_PER_FRAME == 1) {
        FRAMES_PER_SECOND = 60;
        FRAME_SCALE = 0.5f;
        FRAME_STEP = 2;
        D_007474A0.frameShift = 1;
    } else {
        FRAMES_PER_SECOND = 30;
        FRAME_SCALE = 1.0f;
        FRAME_STEP = 4;
        D_007474A0.frameShift = 0;
    }
}

/* The calls to functions in game/outside.h mark where the parts that the port
 * doesn't have yet belong. */
void Game_RunFrame(void) {
    GameWork* work = &D_007474A0;
    memset(&D_00747A2C, 0, 0x14);
    WaitForFrame();
    func_002B4A50(&D_005E79D0);
    D_00753D80 = 0;
    func_0030CAA0();
    func_0031A538((int*)D_00754C80);
    work->frame++;
    func_0015B0C0();
    func_0031A338(D_00754C80);
    Game_ResetText();
    func_0030B090();
    if ((work->flags & FLAG_RESET) && !(work->flags & FLAG_LOADING)) {
        func_0030B420();
        Restart();
        return;
    }
    func_00150AA8(D_004664A0);
    func_002BDBD0(&D_005E80E0);
    func_002BE200(D_005E8140);
    irand();
    FRAME_RANDOM = fRand1_1();
    cTaskManager_runAllMatching(&D_00752C00);
    Game_StepFades();
    func_00307388(&D_00747470);
    cDvd_step(&D_00583F20);
    cSnd_update(&D_005FEE00);
    func_002B4BC0((unsigned char*)&D_005E79D0);
}

void Game_Stop(void) {
    Ps2_StopThreads();
    Draw_FreeMeshes();
    Draw_FreeTextures();
    if (D_005E79D0.track != NULL) {
        cMovie_stopAllTracks(&D_005E79D0);
        cMovie_isIdle(&D_005E79D0); /* lets go of the ones that were just stopped */
    }
}
