/* A room's scenery: how it's made from the room's file, moved, and drawn.
 *
 * Each mesh of the file's models is one object (objScroll). The decompilation has most of what sets one up. This has
 * the parts without C, and the parts that would make packets for the PS2's vector unit: here a mesh goes to the port's
 * renderer, with a style for the whole of it. */
#ifndef GAME_SCENERY_H
#define GAME_SCENERY_H

#include "godhand/objScroll.h"
#include "godhand/ptrVec.h"

/* The description of a mesh of a room, which ScrollSet (godhand/objScroll.h) only names parts of. */
typedef struct SceneryRecord {
    int triangles; /* where they start, from here */
    char unk04[0xC];
    float scale[3];    /* 0x10 */
    float rotation[3]; /* 0x1C */
    float place[3];    /* 0x28 */
    int flags;         /* 0x34 */
    char unk38[4];
    unsigned char kinds; /* 0x3C the kind of fog, and in the high half how it's blended */
    char unk3D[6];
    unsigned char layer; /* 0x43 */
    char unk44[6];
    unsigned char pulseSpeed; /* 0x4A */
    unsigned char pulseSize;  /* 0x4B */
    char unk4C[0x24];
} SceneryRecord; /* 0x70 */

/* The scenery's method table. Its entries say which of the functions below does what. */
enum { SCENERY_MOVE = 10, SCENERY_DRAW = 2, SCENERY_QUEUE = 4, SCENERY_IS_HIDDEN = 6, SCENERY_START = 8 };
extern cVtEnt D_00450CE8[];

void func_00318B58(objScroll* self);                            /* its move for each frame */
void cModel_Trans(cModel* self);                                /* draws it */
void cModel_Tag_set_scr(cModel* self, int priority, int isFar); /* queues its meshes */
int func_00319848(void* self);                                  /* whether it's hidden */
void func_0031D1B0(void);                                       /* makes all of it from the room's file */
void ObjTrans(void);                                            /* draws every object */

#endif
