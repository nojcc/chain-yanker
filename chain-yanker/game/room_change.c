/* Goes from one room to another. The decompilation has the start of this, cDoor_aimJump, but no C for these two. */
#include "bindings/drawing.h"
#include "game/fade.h"
#include "game/floor.h"
#include "game/outside.h"
#include "game/room.h"
#include "game/sound.h"
#include "godhand/cCamManager.h"
#include "godhand/cCoreSave.h"
#include "godhand/cDoor.h"
#include "godhand/cDvd.h"
#include "godhand/cMovie.h"
#include "godhand/cScenario.h"
#include "godhand/cWorldLight.h"
#include "godhand/gameWork.h"
#include "godhand/heapArena.h"
#include "ps2/libc.h"

/* Bits of the game work's flags. */
enum { FLAG_RESET = 0x8000, FLAG_CONTINUED = 0x4000000 };
enum { FLAG_DOOR_WAITS = 0x10000, FLAGS_DOOR = 0x500000 };                               /* flags5D8 */
enum { FLAG_LOCKED = 0x100000 };                                                         /* flags5E0 */
enum { FLAG_UNK5E4_20 = 0x20, FLAG_BETWEEN_ROOMS = 0x8000, FLAG_DOOR_STEP = 0x2000000 }; /* flags5E4 */
enum { FLAG_KEEPS_STAGE = 0x40, FLAG_UNK598_2000000 = 0x2000000 };                       /* flags598 */

/* Bits of the player's progress. */
enum { SAVE_UNK_4000000 = 0x4000000 }; /* flags */
enum { SAVE_NEW_STAGE = 1 };           /* unkB8C */

/* Which of a room's places the player comes in at, in the words that the decompilation's struct leaves unnamed */
#define NEXT_ARG (*(unsigned char*)&D_007474A0.pad5B8[0])
#define PLACE (*(unsigned char*)&D_007474A0.pad5B8[1])
#define NEXT_PLACE (*(unsigned char*)&D_007474A0.pad5B8[2])
#define LAST_PLACE (*(unsigned char*)&D_007474A0.pad5B8[3])

/* Bits of a door's fade, and how the fade is now. */
enum { DOOR_FADE_WHITE = 1, DOOR_FADE_BLACK = 2 };
enum { FADE_ENDED = 4, FADE_IN_KIND = 8, FADE_IN_FRAMES = 15 };
#define BLACK 0xFF000000u
#define WHITE 0x80A0A0A0u
#define CLEAR_WHITE 0xA0A0A0u

/* The objects of the parts that game/outside.c stands in for. They're only passed on. */
extern char D_00574380[], D_00580D20[], D_005864E0[], D_00586AF0[], D_005CAE50[], D_005E8040[], D_005E8640[],
    D_005FEA60[], D_0061A990[], D_007419A0[];
extern void *Cockpit, *D_003BD930, *D_003C2388, *D_003C2558, *D_003C264C;

extern cWorldLight D_00604700;

void Set_bg_mode(int mode, unsigned char r, unsigned char g, unsigned char b);
void cScenario_release(cScenario* scenario);
void cCamManager_setPlCamera(cCamManager* cameras, unsigned char kept);
void cSnd_quietAll(cSnd* sound);
int cSnd_isNoLoopVoice(cSnd* sound);
void cSnd_shutdown(cSnd* sound);
int func_002AD108(void* layouts);
void cDvd_cancelAll(cDvd* self);
void func_0030F5F0(void);
int func_00150078(void);
int Forward149378_1492C8(void);
void func_002A9528(cHeap* heap);
void func_002D73E0(cWorldLight* light);
void func_002D9D48(void* clock, int time);
int func_002006B8(cDoor* door);
void func_00200638(void);

/* Whether a new stage starts with this room. */
static int IsStageStart(int room) {
    static const unsigned short rooms[] = {0x100, 0x200, 0x300, 0x400, 0x500, 0x600, 0x700, 0x802, 0x806};
    unsigned int i;
    for (i = 0; i < sizeof(rooms) / sizeof(rooms[0]); i++) {
        if (rooms[i] == room) {
            return 1;
        }
    }
    return 0;
}

/* Goes on through a door, once it's dark. The original can also use a door to put the player somewhere else in the
 * same room. The port leaves that out until it has the player. */
void func_002000F8(cDoor* self) {
    GameWork* work = &D_007474A0;
    const cDoorPoint* point = &self->point[0];
    if (D_00747470.state != 0 && !(D_00747470.state & FADE_ENDED)) {
        return;
    }
    work->flags5D8 |= FLAG_DOOR_WAITS;
    if (!func_002006B8(self)) {
        return;
    }
    work->flags5E4 &= ~FLAG_UNK5E4_20;
    func_00200638();
    if (point->id == 0xFFFF) {
        return;
    }
    D_005CAC90.state = GAME_LEAVE_ROOM;
    memset(D_005CAC90.unk001, 0, sizeof(D_005CAC90.unk001));
    work->nextRoom = point->id;
    NEXT_ARG = point->arg;
    NEXT_PLACE = point->kind;
    work->startPos[0] = point->pos[0];
    work->startPos[1] = point->pos[1];
    work->startPos[2] = point->pos[2];
    work->startAngle = point->angle;
    work->flags5D8 &= ~FLAGS_DOOR;
    work->flags5E0 &= ~(unsigned int)FLAG_LOCKED;
    work->flags5E4 |= FLAG_BETWEEN_ROOMS;
    if (IsStageStart(work->nextRoom)) {
        func_002D9D48(D_0061A990, 0);
    }
    if (D_00747470.state == 0 || point->arg2 < 0) {
        return;
    }
    if (point->arg2 & DOOR_FADE_WHITE) {
        classFADE_start(&D_00747470, 0, FADE_IN_KIND, 0, WHITE, CLEAR_WHITE, FADE_IN_FRAMES);
    } else if (point->arg2 & DOOR_FADE_BLACK) {
        classFADE_start(&D_00747470, 0, FADE_IN_KIND, 0, BLACK, 0, FADE_IN_FRAMES);
    }
}

/* Stops what goes on in a room. */
static void StopRoom(void) {
    GameWork* work = &D_007474A0;
    const int room = work->room;
    work->flags5E4 &= ~FLAG_DOOR_STEP;
    Set_bg_mode(1, 0, 0, 0);
    classFADE_kill(&D_00747470);
    cMovie_stopAllTracks(&D_005E79D0);
    func_00305B90(D_007419A0);
    cScenario_release(D_003C2F84);
    if ((D_00569B70.data->flags & SAVE_UNK_4000000) &&
        ((room >= 0x40 && room <= 0x42) || room == 0x4E || room == 0x4F)) {
        func_002C0038(D_003C264C);
    } else if (work->flags & FLAG_CONTINUED) {
        func_002BF948(D_003C264C);
    }
    func_00296350(D_00586AF0);
    cSnd_quietAll(&D_005FEE00);
    func_002BE818(D_005E8640);
    func_0030F8B0();
    InitZeroAndSetup_12E800(D_005CAE50);
    work->flags598 &= ~FLAG_UNK598_2000000;
    cCamManager_setPlCamera(&D_00463050, 0);
    cPlayer_resetWorkRecords(Cockpit);
    Tramp_func_0015FF10_001612A8_1612A8(D_003BD930);
    SlotOwner_freeSlots(D_005FEA60);
    func_002AD108(D_003C2388);
}

/* Frees what a room used. */
static void FreeRoom(void) {
    cDvd_cancelAll(&D_00583F20);
    cSnd_shutdown(&D_005FEE00);
    cDataManager_clear(D_00580D20);
    cDataManager_clear(D_005864E0); /* the original also goes through its files one by one */
    func_0030F5F0();
    func_00150078();
    Forward149378_1492C8();
    Draw_FreeMeshes(); /* they were made from what is in the heap */
    func_002A9528(&D_00754240);
    InitPools_1FDFA8(D_00574380);
    RecPool_dispatchUsed(D_005E8040);
    arrayFree(D_005E8040);
    func_002D73E0(&D_00604700);
}

/* Goes to the next room's state: a stage that starts has more to set up. The title screen starts the game again. */
static void Enter(cGame* self) {
    GameWork* work = &D_007474A0;
    cCoreSaveData* save = D_00569B70.data;
    int stage, lastStage;
    work->unk5B6 = work->room;
    LAST_PLACE = PLACE;
    PLACE = NEXT_PLACE;
    work->room = work->nextRoom;
    stage = work->room >> 8;
    lastStage = work->unk5B6 >> 8;
    if (work->room == ROOM_TITLE) {
        work->flags |= FLAG_RESET;
        return;
    }
    self->state = GAME_ENTER_ROOM;
    if (!(save->flags & SAVE_UNK_4000000) || work->room != 0) {
        if ((work->flags598 & FLAG_KEEPS_STAGE) && stage != lastStage && lastStage != 0 && stage != 0) {
            self->state = GAME_CLEAR_STAGE;
        } else if (save->unkB8C & SAVE_NEW_STAGE) {
            self->state = GAME_CLEAR_STAGE;
            save->unkB8C &= ~SAVE_NEW_STAGE;
        }
    }
    memset(self->unk001, 0, sizeof(self->unk001));
}

void func_002A67D0(cGame* self) {
    enum { SHOW_LOADING, STOP, WAIT_FOR_SOUND, WAIT, WAIT_MORE, FREE };
    switch (self->unk001[0]) {
    case SHOW_LOADING:
        cNowLoading_executeTask(D_003C2558);
        break;
    case STOP:
        StopRoom();
        break;
    case WAIT_FOR_SOUND:
        func_0030F8B0();
        if (cSnd_isNoLoopVoice(&D_005FEE00) != 1) {
            func_001FE748(D_00580D20);
            func_001FE748(D_005864E0);
            return;
        }
        break;
    case WAIT:
    case WAIT_MORE:
        break;
    case FREE:
        FreeRoom();
        Enter(self);
        return;
    default:
        return;
    }
    self->unk001[0]++;
}
