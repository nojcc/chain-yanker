/* The player. The decompilation has no C yet for any of the functions here, so these are the port's own, and they only
 * have what it takes for him to stand in a room. They can go once it does. */
#include "game/player.h"

#include "bindings/system.h"
#include "game/data.h"
#include "game/model.h"
#include "game/motion.h"
#include "game/room.h"
#include "godhand/cCamera.h"
#include "godhand/cCollisionSolid.h"
#include "godhand/cCoreSave.h"
#include "godhand/cGameObj.h"
#include "godhand/cHeatSys.h"
#include "godhand/gameWork.h"
#include "godhand/pl00.h"
#include "ps2/libc.h"

/* What is where in the player, past what the decompilation names. */
#define AT(type, player, offset) (*(type*)((char*)(player) + (offset)))
enum {
    AT_PLACE_A = 0x490,
    AT_RANGE_A = 0x5E8,
    AT_RANGE_B = 0x5EC,
    AT_HANGING = 0x68C, /* the pieces at his waist */
    AT_EXTRA_MESH = 0x1550,
    AT_HANDS = 0x1554, /* four meshes for one hand, then four for the other */
    AT_FIRST_MESH = 0x1574,
    AT_FALL_STEP = 0x1604,
    AT_FALL_SPEED = 0x1608
};
enum { HAND_COUNT = 8, FIRST_HAND_WITH_TAG = 4 };

enum { MODEL_PLAYER = 0x8000000, NODE_TAG_PLAYER = 0x40000000, PLAYER_USUAL_TEXTURES = 0x20 };
enum { HANGING_PIECES = 0x101, HANGS_FROM_BONE = 0x11, NO_FILE = 0xFFFF };
enum { USUAL_RANGE = 0x72, NOT_WALLS = 2 };

/* Motions in his file, each before its sequence. He has two to stand with, and others while his power is full or used.
 */
enum {
    MOTION_STAND = 9,
    MOTION_STAND_FULL_C = 11,
    MOTION_STAND_FULL = 167,
    MOTION_STAND_FULL_A = 169,
    MOTION_STAND_FULL_B = 171,
    MOTION_STAND_B = 173
};
enum { FRAMES_TO_GO_OVER = 10 };

/* What the third number of his state says while he stands: which motion is next. */
enum { STAND_ANY, STAND_USUAL, STAND_OTHER };

/* Two bones that keep their place when one motion goes over into another. */
enum { BONE_A = 0x1B, BONE_B = 0x1C, BONE_FLAG_A = 0x1000000, BONE_FLAG_B = 0x2000000 };

#define PLAYER_POINTER (*(void**)&((char*)&D_007474A0)[0x5F4])
#define PLAYER_LEVEL (((const unsigned char*)&D_007474A0)[0x5B1])

extern char D_00463050[];
extern cHeatSys D_005CB000; /* how full his power is */

const char* SearchData(const void* pack, const char* name, int number);
void* CreateObj(int kind, int dataId);
int cPlBase_Initialize(void);
void pl01__SetParent(void* object, void* parent, int bone);
void cParts_setRotationOrder(void* self, int order);
cModelNode* cModel_getMeshPtr_14B730(cModel* self, const char* name);
void cModel_calcParts(cModel* self);
void cModel_calcWorldParts(cModel* self);
int irand(void);
int cHeatSys_GetHeatLv(void* power);
void cHeatSys_SetHeatMode(void* power, unsigned char mode);
void cObjBase_addNullSpeed(void* self, float part);
void cObjBase_addNullSpeed_Rotation(void* self, float part);
void func_001236E8(void* player); /* shows the meshes of his hands that the motion asks for */
void MtxInitTransVec(void* to, void* place);
void MtxMulRotVec(void* to, void* from, void* rotation, int order);
void cPlCamera_SetNormalZoomOutMode(void* camera, void* pose, int isAtOnce);

/* His model, with the textures in whichever of three formats the file has. */
static int MakeModel(pl00* self) {
    const char* file = self->base.pack;
    const char* textures;
    int isPacked = 0;
    if (file == NULL) {
        return 0;
    }
    textures = SearchData(file, D_0041B810, 0);
    if (textures == NULL) {
        textures = SearchData(file, D_0041B818, 0);
        isPacked = textures != NULL;
    }
    if (textures == NULL) {
        textures = SearchData(file, D_0041B820, 0);
    }
    return cModel_setupModel(self, (char*)SearchData(file, D_0041B808, 0), (char*)textures, NULL, isPacked);
}

static void MakeHangingPieces(pl00* self) {
    cGameObj* pieces = CreateObj(HANGING_PIECES, NO_FILE);
    AT(void*, self, AT_HANGING) = NULL;
    if (pieces != NULL && CVCALL_FN(pieces, PLAYER_START, int (*)(void*))(CVCALL_THIS(pieces, PLAYER_START))) {
        AT(void*, self, AT_HANGING) = pieces;
        pl01__SetParent(pieces, self, HANGS_FROM_BONE);
    }
}

static void SetBoneFlags(pl00* self, int number, int flags) {
    if (number < self->base.partNum) {
        ((cParts*)self->base.children[number])->partFlags |= CPARTS_NO_BLEND | flags;
    }
}

static void Tag(cModelNode* node) {
    if (node != NULL) {
        node->tag |= NODE_TAG_PLAYER;
    }
}

/* Each costume shows other meshes. */
static void ChooseMeshes(pl00* self) {
    static const char* const hands[HAND_COUNT] = {D_0041B838, D_0041B840, D_0041B848, D_0041B850,
                                                  D_0041B858, D_0041B860, D_0041B868, D_0041B870};
    cModel* model = (cModel*)self;
    const int costume = cCoreSave_getCostumeNo(&D_00569B70);
    const int isOdd = costume >= 0 && costume < 8 && (costume & 1);
    cModelNode* extra = cModel_getMeshPtr_14B730(model, D_0041B828);
    int i;
    if (isOdd) {
        cModelNode_hide(extra);
        extra = NULL;
    }
    AT(cModelNode*, self, AT_EXTRA_MESH) = extra;
    AT(cModelNode*, self, AT_FIRST_MESH) = cModel_getMeshPtr_14B730(model, D_0041B830);
    for (i = 0; i < HAND_COUNT; i++) {
        AT(cModelNode*, self, AT_HANDS + i * 4) = cModel_getMeshPtr_14B730(model, hands[i]);
    }
    if (!isOdd) {
        for (i = FIRST_HAND_WITH_TAG; i < HAND_COUNT; i++) {
            Tag(AT(cModelNode*, self, AT_HANDS + i * 4));
        }
    }
    switch (costume) {
    case 1:
    case 3:
        break;
    case 2:
        Tag(cModel_getMeshPtr_14B730(model, D_0041B880));
        break;
    case 4:
    case 6:
        Tag(cModel_getMeshPtr_14B730(model, D_0041B888));
        cModelNode_hide(cModel_getMeshPtr_14B730(model, D_0041B890));
        break;
    case 5:
    case 7:
        cModelNode_hide(cModel_getMeshPtr_14B730(model, D_0041B890));
        cModelNode_hide(cModel_getMeshPtr_14B730(model, D_0041B898));
        break;
    default:
        Tag(cModel_getMeshPtr_14B730(model, D_0041B878));
        break;
    }
}

/* Starts one of the motions in his file, if it has it. */
static void StartMotion(pl00* self, int number, int blend) {
    const int* file = (const int*)self->base.pack;
    const int address = (int)self->base.pack;
    if (file[0] <= number) {
        Ps2_LogWarning("The player's file doesn't have the motion that the game asked for");
        return;
    }
    func_002A8578(self, address + file[1 + number], address + file[2 + number], blend, 0.0f, 0, 0);
}

/* The original also makes his shadow and what hits him and others. */
int func_00107F58(void* player) {
    pl00* self = player;
    cModel* model = player;
    const int level = PLAYER_LEVEL;
    int vital;
    cPlBase_Initialize();
    if (!MakeModel(self)) {
        Ps2_LogWarning("The player's model couldn't be made");
        return 0;
    }
    self->base.texFlags |= MODEL_PLAYER;
    PLAYER_POINTER = self;
    MakeHangingPieces(self);
    cParts_setRotationOrder(self, 4);
    SetBoneFlags(self, BONE_A, BONE_FLAG_A);
    SetBoneFlags(self, BONE_B, BONE_FLAG_B);
    self->base.hpMax = (short)cCoreSave_getVitalMax(&D_00569B70);
    vital = cCoreSave_getVital(&D_00569B70);
    self->base.hp = (short)(vital < self->base.hpMax ? vital : self->base.hpMax);
    ChooseMeshes(self);
    self->unk15F4 |= PLAYER_USUAL_TEXTURES;
    self->unk5DC = self->base.speedRate;
    AT(float, self, AT_FALL_STEP) = 0.02f;
    AT(float, self, AT_FALL_SPEED) = 0.0f;
    AT(int, self, AT_RANGE_A) = AT(int, self, AT_RANGE_B) = USUAL_RANGE;
    StartMotion(self, MOTION_STAND, 0);
    moveMotion(self);
    cModel_calcParts(model);
    IK_InverseKinematics(self->base.ik, self);
    cModel_calcWorldParts(model);
    cHeatSys_SetHeatMode(&D_005CB000, 0);
    memcpy(&AT(cVec, self, AT_PLACE_A), self->base.pos, 3 * sizeof(float));
    memcpy(&self->unk630, self->base.pos, 3 * sizeof(float));
    self->unk600 = level >= 2 && level <= 8 ? 1.0f + 0.2f * (float)(level - 1) : 1.0f;
    Room_LogMissing("the player's shadow");
    return 1;
}

/* Chooses how he stands. Now and then it's the other motion, once. */
static int ChooseStand(pl00* self) {
    const int isFull = cHeatSys_GetHeatLv(&D_005CB000) != 0;
    const int isUsed = D_005CB000.mode != 0;
    const int isOther = self->base.stepArg == STAND_OTHER || (self->base.stepArg == STAND_ANY && (irand() & 1));
    self->stepCount = 0;
    if (isOther) {
        self->base.stepArg = STAND_OTHER;
        self->stepCount = 2;
    }
    if (isUsed) {
        if (!isOther) {
            return MOTION_STAND_FULL_A;
        }
        return (irand() & 1) && self->unk690 != 0 ? MOTION_STAND_FULL_B : MOTION_STAND_FULL_C;
    }
    if (isFull) {
        unsigned int choice;
        if (!isOther) {
            return MOTION_STAND_FULL;
        }
        choice = (unsigned int)irand() % 3;
        if (choice == 1 && self->unk690 != 0) {
            return MOTION_STAND_FULL_B;
        }
        return choice == 2 ? MOTION_STAND_FULL_C : MOTION_STAND_FULL_A;
    }
    return isOther ? MOTION_STAND_B : MOTION_STAND;
}

/* What he does while he stands. In the original he also turns with the stick here, looks for enemies, holds what he
 * has picked up, and goes on to everything else that he can do. */
void func_0010BE18(void* player) {
    pl00* self = player;
    if (self->base.hp <= 0) {
        self->base.hp = 1;
    }
    if (self->base.step == 0) {
        StartMotion(self, ChooseStand(self), FRAMES_TO_GO_OVER);
        self->base.step = 1;
    }
    if (self->base.step == 1) {
        if (moveMotion(self)) {
            if (self->stepCount != 0) {
                self->stepCount--;
            }
            if (self->base.stepArg == STAND_OTHER) {
                self->base.step = 0;
                self->base.stepArg = STAND_USUAL;
            } else if (self->base.stepArg < STAND_OTHER && (irand() & 3) == 0 && self->stepCount <= 0) {
                self->base.step = 0;
                self->base.stepArg = STAND_OTHER;
            }
        }
        cObjBase_addNullSpeed_Rotation(self, 1.0f);
        cObjBase_addNullSpeed(self, 1.0f);
    }
}

/* The original goes on with everything he does, from the pad to what he hits, and keeps him on the floor. */
void func_00108AB0(void* player) {
    pl00* self = player;
    if (D_00747A78 < 0) {
        return;
    }
    func_0010BE18(self);
    func_001236E8(self);
    cModel_calcParts(player);
    IK_InverseKinematics(self->base.ik, self);
    cModel_calcWorldParts(player);
    memcpy(&AT(cVec, self, AT_PLACE_A), self->base.pos, 3 * sizeof(float));
}

void func_0031C5C0(void) {
    GameWork* work = &D_007474A0;
    cGameObj* player = (cGameObj*)work->playerObj;
    cVec place = {work->startPos[0], work->startPos[1] + 0.2f, work->startPos[2], 1.0f};
    cVec below = place;
    cVec hit = place;
    work->flags5E4 &= ~0x8000;
    work->flags598 &= ~0x41;
    below.y -= 5.0f;
    if (work->room != GAMEWORK_ROOM_NOPLAYER &&
        ChkLine(&place, &below, &hit, NULL, NOT_WALLS, 0, 0, 0, 0, 0, 0, 0, 1)) {
        place.y = hit.y;
    }
    memcpy(player->pos, &place, 3 * sizeof(float));
    player->rot.x = player->rot.z = 0.0f;
    player->rot.y = work->startAngle;
    memcpy(&AT(cVec, player, AT_PLACE_A), &place, 3 * sizeof(float));
    memcpy(&player->mtx[12], &place, 3 * sizeof(float));
    memcpy(&player->mtxLocal[12], &place, 3 * sizeof(float));
    MtxInitTransVec(player->mtx, player->pos);
    MtxMulRotVec(player->mtx, player->mtx, &player->rot, player->rotOrder);
    cModel_calcParts((cModel*)player);
    cPlCamera_SetNormalZoomOutMode(D_00463050, NULL, 0);
}
