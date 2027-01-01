/* What starts and ends the game, and the part of its main loop that belongs to the PS2's system. */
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
#include "godhand/vblank.h"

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
    cMovie_initialize(1, 0xFFFF);
    func_002D9B70(1, 0xFFFF);
    func_003182D8(1, 0xFFFF);
    ForwardGlobalIfFlagSet_149550(1, 0xFFFF);
    func_00150608(1, 0xFFFF);
    func_00139010(1, 0xFFFF);
}

/* Handles a vertical blank: D_00753D80 counts them since the last frame, and D_00753D84 says that the last picture
 * waits to be shown. The original sends the packet that shows it here, and the port shows it in func_0030CB30. With
 * PAL the original also starts timer 0 again once a movie has begun. */
int func_0030B148(void) {
    D_00753D80++;
    if (GameWork_isPal() || D_00753D80 >= D_007474A0.unk569) {
        D_00753D84 = 0;
    }
    if (!GameWork_isPal()) {
        func_002CA690(&D_005FEE00);
    }
    D_007474A0.field = (int)(Ps2_VblankCount() & 1);
    return 1;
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
