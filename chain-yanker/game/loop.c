/* What starts and ends the game, and the parts of its main loop that belong to the PS2's system. */
#include "game/game.h"

#include "bindings/drawing.h"
#include "bindings/kernel.h"
#include "bindings/system.h"
#include "game/data.h"
#include "game/draw.h"
#include "game/file_table.h"
#include "game/movie.h"
#include "game/sound.h"
#include "godhand/cScenario.h"
#include "godhand/gameWork.h"

/* How many vertical blanks there have been since the last frame. */
extern volatile unsigned int D_00753D80;

void func_0030AC40(void);
void func_0030E568(int initialize, int priority);
void* func_002D50C0(void* manager);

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

/* What the game can't start without and the port doesn't have. These are the first ones in chain-yanker/waiting.txt. */
static const char kMissing[] =
    "The game can't start. It needs these functions, which aren't in the port yet because the "
    "decompilation has no matching C for them:"
    "\n  func_0030AC40"
    "\n  func_001FF858"
    "\n  func_00201290"
    "\n  func_0030F518"
    "\n  func_00377FA0"
    "\n  cSndMemHeap_Alloc"
    "\n  func_002B5028"
    "\n  func_0031B560"
    "\n  capVu0Atan2"
    "\n  Adjust_theta";

int Game_CanStart(void) {
    if (!Game_LoadData()) {
        return 0;
    }
    Ps2_LogError(kMissing);
    return 0;
}

void Game_Run(void) {
    func_0030AC40();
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
