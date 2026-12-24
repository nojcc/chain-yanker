/* The game's global objects and constant tables that the startup and the tasks
 * use. */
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

/* The files that func_0030D5C8 loads, by the number that D_003C3CC4 gives them.
 * The first two are for the player. */
enum { LOADED_FILE_COUNT = 0x21 };
void* D_00752C38[LOADED_FILE_COUNT];

/* Objects, by their id, and their places in D_00752C38. */
static int sStartupObjects[][2] = {{0x201, 0x1A}, {0xFFFF, 0}};
int* D_003C3CC4 = &sStartupObjects[0][0];

/* The files that the startup loads. */
char* D_003C3BC8[] = {
    0,
    "sys/main.dat",
    "sys/main.bin",
    "sys/main_1.bin",
    "sys/main_usa.bin",
    "sys/main_3.bin",
    "sys/main_4.bin",
    "sys/main_5.bin",
    "sys/main_6.bin",
    "sys/main_7.bin",
    "sys/rooms.dat",
};
char D_0044E030[] = "/sys/font.tm2";
char D_0044E040[] = "/sys/font2.tm2";

/* What an object's file name is made of: its kind's folder and a number. */
char* D_003C3BF8[] = {"zz", "aa", "bb", "cc", "dd", "ee", "ff"};
char D_003C3C18[] = "01234567ABCDEFGH";

/* The name of the id data in a language's file. */
char D_00450540[] = "TAG";

/* The font for debug text. */
FileBuf D_0061B280;

/* The player's progress, and what the player did in each room. */
cCoreSave D_00569B70;
cCoreSaveData D_005686D0;
cRoomSave D_005E8658;
cRoomSaveData D_005E9CB8[ROOMSAVE_PAGE_NUM];

/* func_0030F348, a Mersenne Twister. */
unsigned int D_00754250[624];
int D_003C3D08 = 625; /* not seeded */
unsigned int D_003C3D10[2] = {0, 0};
int D_00747B10;
int D_00747B14;

int D_00755BC8; /* 1 once the global objects are constructed */
