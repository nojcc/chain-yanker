/* The game's global objects that the startup and the tasks use. */
#include "game/data.h"
#include "game/decomp.h"
#include "godhand/cCoreSave.h"
#include "godhand/cRoomSave.h"
#include "godhand/cScenario.h"
#include "godhand/cTaskManager.h"
#include "godhand/fileBuf.h"

int func_002D5610(char** manager, int slot);

/* The virtual functions of cTaskManager. */
cTaskManagerVt D_0044D1C8 = {.allocSlot = (int (*)(void*, int))func_002D5610};

cTaskManager D_00752C00;
static cScenario sScenario;
cScenario* D_003C2F84 = &sScenario;

/* The files that func_0030D5C8 loads, by the number that D_003C3CC4 gives them. The
 * first two are for the player. */
void* D_00752C38[LOADED_FILE_COUNT];

/* The font for debug text. */
FileBuf D_0061B280;

/* The player's progress, and what the player did in each room. */
cCoreSave D_00569B70;
cCoreSaveData D_005686D0;
cRoomSave D_005E8658;
cRoomSaveData D_005E9CB8[ROOMSAVE_PAGE_NUM];

/* func_0030F348, a Mersenne Twister. */
unsigned int D_00754250[624];
int D_00747B10;
int D_00747B14;

int D_00755BC8; /* 1 once the global objects are constructed */
