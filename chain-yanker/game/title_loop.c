/* Temporary: the task that runs the title screen, and only that. In the original,
 * func_002A5998 runs the game's room system, which loads a room's module and calls it, and
 * the title screen is one of its rooms. This loop stands in for the room system, and is to
 * be replaced by it. Where the original would leave the title for the first level, this
 * goes back to the title. */
#include <stddef.h>

#include "game/decomp.h"
#include "game/fade.h"
#include "game/outside.h"
#include "game/sound.h"
#include "game/title.h"
#include "godhand/cScenario.h"
#include "godhand/cTaskManager.h"
#include "godhand/gameWork.h"

/* The title screen's number among the rooms */
enum { ROOM_TITLE = 0x20 };

void func_002A5998(void) {
    int hasTitle;
    D_007474A0.room = ROOM_TITLE;
    func_002CABE8(&D_005FEE00);
    hasTitle = !Game_AreFadesRepeating() && Title_Start();
    for (;;) {
        if (hasTitle) {
            Title_Move();
            if (Title_IsLeaving()) {
                cScenario_beginRoomJump_2C4548(D_003C2F84, 0, NULL, 0.0f, 0, 0, 0);
                Title_ShowAgain();
            }
        }
        cTaskWork_sleep(D_00752C00.cur, 1);
    }
}
