/* Sets up a room, and holds what the port has in place of the rooms' modules. The decompilation has the loop that
 * runs one room after another (func_002A5998), but no C for either of these.
 *
 * On the disc most rooms have a module with code of their own. The port never runs a module's code, so
 * func_002BE838 gives the title screen functions of the port's own instead. */
#include "game/room.h"

#include "bindings/drawing.h"
#include "bindings/system.h"
#include "game/data.h"
#include "game/fade.h"
#include "game/floor.h"
#include "game/outside.h"
#include "game/sound.h"
#include "game/title.h"
#include "godhand/cCoreSave.h"
#include "godhand/cMovie.h"
#include "godhand/cScenario.h"
#include "godhand/cTaskManager.h"
#include "godhand/cWorldLight.h"
#include "godhand/gameWork.h"
#include "godhand/heapArena.h"
#include "ps2/libc.h"

/* Bits of the game work's flags. */
enum {
    FLAG_NEW_GAME = 0x10, /* the game has just started */
    FLAG_LOADED = 0x40,   /* with the player's progress from a memory card */
    FLAG_PINNED = 0x80,   /* the files of the startup are in the list of loaded files */
    FLAG_NO_PICTURE = 0x100,
    FLAG_LEAVING = 0x200,
    FLAG_FILES_READY = 0x400, /* the startup has loaded all of its files */
    FLAG_CONTINUED = 0x4000000
};

/* The words of the game work that the decompilation's struct leaves unnamed. */
#define UNK588 (*(int*)&D_007474A0.pad588[0]) /* 0x588 */
#define UNK5D4 (*(short*)&D_007474A0.pad5D4[0])
#define UNK5EC (&D_007474A0.pad5E8[4])
#define UNK5F8 (*(int*)&D_007474A0.pad5F8[0])

#define PLAYER_FILE_CHANGED 0x800000 /* UNK588: load it again */

/* The files that the startup leaves for a room: the player's two, and those of D_003C3CC4 */
enum { FIRST_PLAYER_FILE = 0x100, LAST_FILE = 0xFFFF };
extern void* D_00752C38[LOADED_FILE_COUNT];

/* The objects of the parts that game/outside.c stands in for. They're only passed on. */
extern char D_00462FC0[], D_00463050[], D_004664A0[], D_00568288[], D_00574380[], D_00580D20[], D_00583EC0[],
    D_005864F0[], D_00586AB0[], D_00586C00[], D_005CAE50[], D_005E8040[], D_005E8640[], D_005FEA60[], D_0061A990[],
    D_007419A0[], D_00747B20[];
extern void *Cockpit, *D_003BD930, *D_003C2380, *D_003C23A4, *D_003C2558, *D_003C2648, *D_003C264C;
extern cWorldLight D_00604700;
void func_002D6F40(cWorldLight* self);
void cWorldLight_Light_curent_set(cWorldLight* self, int number);
void func_0031D1B0(void); /* makes the scenery */
extern struct cCamera* D_005CAFF0;

void* SearchData(const void* pack, const char* name, int number);
int func_003A6C58(char* to, const char* format, ...); /* sprintf */
void func_002C32F0(cScenario* scenario);              /* finds the room's record */
void ClearInputState_2C33D8(cScenario* scenario);     /* calls its first function */
void ResetActorState_2C3440(cScenario* scenario);     /* and its second one */
void func_002D9BC8(void* clock);
void func_002CA8C8(cSnd* sound);
void func_0030D8E0(int file);
void ForwardVtableCall_138210(struct cCamera* camera); /* sets it as it is at first */
void func_0031CC48(void);                              /* loads the room's file */
void System_initPools(void);                           /* makes the lists and heaps for its objects */
void Obj0000_Set_Short_00_1FFE08(void* door);

static RoomRecord* Record(void) {
    return (RoomRecord*)D_003C2F84->script;
}

static void WaitFrame(void) {
    cTaskWork_sleep(D_00752C00.cur, 1);
}

/* The title screen */
static void StartTitle(void) {
    if (!Title_Start()) {
        Record()->move = NULL; /* it has logged why */
    }
}

void Room_LogMissing(const char* what) {
    enum { MOST = 32 };
    static const char* logged[MOST];
    static int count, room = NO_ROOM;
    char text[0x100];
    int i;
    if (room != D_007474A0.room) {
        room = D_007474A0.room;
        count = 0;
    }
    for (i = 0; i < count; i++) {
        if (logged[i] == what) {
            return;
        }
    }
    if (count < MOST) {
        logged[count++] = what;
    }
    func_003A6C58(text, "Room %03x has something that the port doesn't have yet: %s", room, what);
    Ps2_LogWarning(text);
}

/* The lists of objects and enemies in a room's file start with their name and how many there are. */
static void LogMissingParts(void) {
    const int* objects = SearchData(D_007474A0.pack, D_0044AD70, 0);
    const int* enemies = SearchData(D_007474A0.pack, D_0044AD68, 0);
    if (objects != NULL && objects[1] > 0) {
        Room_LogMissing("objects, such as doors and boxes");
    }
    if (enemies != NULL && enemies[1] > 0) {
        Room_LogMissing("enemies");
    }
}

/* Loads a module. On the PS2 that's code from the disc, which adds its functions to the room's record. The port has
 * functions of its own for the title screen, and none for the other rooms. */
void func_002BE838(void* modules, char* path, int slot) {
    RoomRecord* record = Record();
    (void)modules;
    (void)path;
    (void)slot;
    if (record->room == ROOM_TITLE && !Game_AreFadesRepeating()) {
        record->start = StartTitle;
        record->move = Title_Move;
    } else {
        Room_LogMissing("code of its own, which can also hide parts of the scenery");
    }
}

/* Adds the files that the startup loaded to the list of the ones that levels use. */
static void PinFiles(void) {
    const int* object;
    while (!(D_007474A0.flags & FLAG_FILES_READY)) {
        WaitFrame();
    }
    cDataManager_addPinnedData(D_00580D20, FIRST_PLAYER_FILE, D_00752C38[0]);
    cDataManager_addPinnedData(D_00580D20, FIRST_PLAYER_FILE + 1, D_00752C38[1]);
    for (object = D_003C3CC4; object[0] != LAST_FILE; object += 2) {
        cDataManager_addPinnedData(D_00580D20, object[0], D_00752C38[object[1]]);
    }
    D_007474A0.flags |= FLAG_PINNED;
}

/* Loads the player's file if there's another costume than last time. */
static void LoadPlayer(void) {
    static const int files[] = {0x100, 0x102, 0x105, 0x10F, 0x107, 0x110, 0x10E, 0x111};
    const unsigned int costume = cCoreSave_getCostumeNo(&D_00569B70);
    if (costume != cCoreSave_getPrevCostumeNo(&D_00569B70) || (UNK588 & PLAYER_FILE_CHANGED) ||
        (D_007474A0.flags & FLAG_LOADED)) {
        func_0030D8E0(files[costume < sizeof(files) / sizeof(files[0]) ? costume : 0]);
        cCoreSave_resetCostumeNo(&D_00569B70, (unsigned char)costume);
    }
}

/* Loads the room's file and makes the lists and the heaps for its objects. Returns 0 if it can't. */
static int LoadRoom(cGame* self) {
    GameWork* work = &D_007474A0;
    Draw_FreeMeshes(); /* they were made from what is in the heap */
    func_002A94F0(&D_00754220);
    work->pack = NULL; /* it stays as it is if there's no file */
    func_0031CC48();
    if (work->pack == NULL || SearchData(work->pack, D_0044AD60, 0) == NULL) {
        char path[0x80];
        func_003A6C58(path, D_00450EC0, work->room >> 8, work->room >> 8, work->room & 0xFF);
        Ps2_Log("The game can't go on: %s is missing or isn't what the port expects", path);
        self->state = GAME_STOPPED;
        return 0;
    }
    System_initPools();
    return 1;
}

/* This leaves out what the original only does in its debug mode. The calls to functions in game/outside.h mark where
 * the parts that the port doesn't have yet belong. Where the original gives them something from the room's file,
 * this gives them NULL. */
void func_002A5EC0(cGame* self) {
    GameWork* work = &D_007474A0;
    memset(&work->flags5D8, 0, 8);
    memset(&work->flags5E0, 0, 4);
    memset(UNK5EC, 0, 8);
    if (!(work->flags & FLAG_CONTINUED)) {
        self->unk004 = 0;
    }
    if (work->room != ROOM_TITLE && !(work->flags & FLAG_PINNED)) {
        PinFiles();
    }
    if (!(work->flags & FLAG_NEW_GAME)) {
        cNowLoading_executeTask(D_003C2558);
    }
    LoadPlayer();
    UNK5F8 = 0;
    work->playerObj = NULL;
    func_002D9BC8(D_0061A990);
    func_002C32F0(D_003C2F84);
    ForwardVtableCall_138210(D_005CAFF0);
    func_002CA8C8(&D_005FEE00);
    func_002BF150(D_003C2648);
    while (!cMovie_isIdle(&D_005E79D0)) {
        WaitFrame();
    }
    InitEspWork();
    InitEmitterWork();
    func_002A6C78(self);
    if (!LoadRoom(self)) {
        return;
    }
    Record()->prepare = NULL;
    Record()->start = NULL;
    Record()->move = NULL;
    func_002BE708(D_005E8640, work->room);
    if (work->room != ROOM_TITLE) {
        LogMissingParts();
    }
    ClearInputState_2C33D8(D_003C2F84);
    func_002CABE8(&D_005FEE00);
    func_002B8B50(D_005E8040);
    func_00305A68(D_007419A0);
    func_002993A0(D_00586C00);
    func_002D6F40(&D_00604700);
    func_001509A0(D_004664A0);
    cHookList_callAll(Cockpit);
    func_001FDF88(D_00574380);
    func_00134690((struct cCollisionSolidManage*)D_00462FC0);
    func_002A71B0();
    func_0031D1B0();
    func_0012E670(D_005CAE50);
    func_00307A60(D_00747B20);
    func_0031C4E0();
    work->flags598 &= ~0x40;
    work->flags5E4 &= ~0x8000;
    func_002BF8F8(D_003C264C);
    UNK5D4 = 20;
    func_00150C10(D_004664A0, NULL, 1);
    func_0015FEE0(D_003BD930);
    func_00299860();
    cFont_setMessageTextures(D_003C2380);
    cMessage_initWinList(D_003C23A4);
    func_002C0F90(D_005FEA60);
    cActionButton_resetEntries(D_00568288);
    Obj0000_Set_Short_00_1FFE08(D_00583EC0);
    if (work->room != ROOM_TITLE) {
        func_00290230(D_005864F0);
    }
    cCoreSave_spawnItems(&D_00569B70);
    if (!(work->unk590 & 0x10000000)) {
        cEmSetParam_roomInit(D_00586AB0);
        cEmSetParam_setEmData(D_00586AB0, NULL);
    }
    if (!(work->unk590 & 0x8000000)) {
        cOmSetParam_setOmData(NULL, NULL);
    }
    cAreaCamManager_SetData(D_00463050 + 0xFF4, NULL);
    ResetActorState_2C3440(D_003C2F84);
    func_0031BE78(self->path);
    if (!(work->flags598 & 0x80000)) {
        func_0031C1D0(self->path, NULL);
    }
    self->rate = 0.5f;
    work->unk569 = 2;
    self->state = GAME_RUN_ROOM;
    if (!(work->flags & (FLAG_NEW_GAME | FLAG_NO_PICTURE))) {
        cNowLoading_exitTask(D_003C2558);
    }
    work->flags &= ~(FLAG_NEW_GAME | FLAG_NO_PICTURE);
    cWorldLight_Light_curent_set(&D_00604700, 0);
    cSnd_BgmStageChange(&D_005FEE00);
    self->subScrWait = 15;
    work->flags &= ~(0x2 | FLAG_LOADED | FLAG_LEAVING | 0x1000000 | FLAG_CONTINUED);
    UNK588 &= ~PLAYER_FILE_CHANGED;
    work->flags5E0 &= ~0x2000000u;
}
