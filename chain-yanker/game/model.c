/* Models with bones: how one is made from its file, and where its bones are. The decompilation has no C yet for any of
 * the functions here, so these are the port's own. They can go once it does, apart from cModel_setupModel, whose
 * original also makes packets for the graphics chip. */
#include "game/model.h"

#include <stddef.h>

#include "bindings/system.h"
#include "bindings/vu0.h"
#include "game/scenery.h"
#include "godhand/gameWork.h"
#include "godhand/mtx.h"
#include "ps2/libc.h"

/* Bits of the game work's flags that say what there was no room for. */
enum { NO_ROOM_FOR_BONES = 0x800000, NO_ROOM_FOR_MESH = 0x400000, NO_ROOM_FOR_PACKET = 0x200000 };

/* What a node starts with. */
enum { NODE_DRAWN = 0x1080, NODE_PACKED = 0x2000000, NODE_TM3 = 0x8000000, NODE_TM3_PACKED = 0x4000000 };

/* Bits of func_001501D0's flags: it goes the long way if only the second is set. */
enum { BONE_KEEP_SCALE = 0x4, BONE_OWN_SCALE = 0x40000 };

extern float D_003BD8B0[]; /* the axis that points up */
extern char D_00754220[];

void* _MemoryAlloc(unsigned int size, int align, void* heap);
void* func_001500C0(void); /* allocates a bone */
void func_00149E60(cModel* self);
void cModel_removeMesh(cModel* self);
cParts* cModel_getPart(cModel* self, int number);
cModelNode* GetActiveState_149310(void);
int cBoundingBox(cBox* box);
void cBoundingBox__dtor(cBox* box, int mode);
void cModel_addMesh(cModel* self, cModelNode* node, cBox* box);
void cModel_calcParts(cModel* self);
void MtxMultiply(float* to, float* a, void* b);
void MtxMulTransVec(float* to, float* from, void* place);
void MtxMulScaleVec(void* to, void* from, void* scale);
void MtxMulRotVec(void* to, void* from, void* rotation, int order);
void MtxInitRotQuaternion(float* to, float* quaternion);
void Quaternion_SetRotationAxis(cVec* to, cVec* axis, float angle);
void func_0015A6A0(float* to, float* a, float* b, float part);
float capVu0LengthSq(void* vector);

void MtxInverse(float* to, float* from) {
    const float a = from[0], b = from[1], c = from[2];
    const float d = from[4], e = from[5], f = from[6];
    const float g = from[8], h = from[9], i = from[10];
    const float x = from[12], y = from[13], z = from[14];
    const float size = a * e * i + d * h * c + g * b * f - c * e * g - b * d * i - a * f * h;
    float part;
    if (size == 0.0f) {
        sceVu0UnitMatrix(to);
        return;
    }
    part = 1.0f / size;
    to[0] = (e * i - f * h) * part;
    to[1] = -(b * i - c * h) * part;
    to[2] = (b * f - c * e) * part;
    to[3] = 0.0f;
    to[4] = -(d * i - f * g) * part;
    to[5] = (a * i - c * g) * part;
    to[6] = -(a * f - c * d) * part;
    to[7] = 0.0f;
    to[8] = (d * h - e * g) * part;
    to[9] = -(a * h - b * g) * part;
    to[10] = (a * e - b * d) * part;
    to[11] = 0.0f;
    to[12] = -(x * to[0] + y * to[4] + z * to[8]);
    to[13] = -(x * to[1] + y * to[5] + z * to[9]);
    to[14] = -(x * to[2] + y * to[6] + z * to[10]);
    to[15] = 1.0f;
}

void func_001501D0(cParts* bone, int flags) {
    float* parent = bone->parent->mtx;
    if ((flags & (BONE_KEEP_SCALE | BONE_OWN_SCALE)) != BONE_OWN_SCALE) {
        MtxMultiply(bone->mtx, parent, bone);
    } else {
        /* The parent's scale moves this bone but doesn't change its shape. */
        const cVec* scale = &bone->parent->scaleCalc;
        cVec turn __attribute__((aligned(16)));
        cVec back __attribute__((aligned(16)));
        turn.x = bone->rot.x + bone->rotAdd.x;
        turn.y = bone->rot.y + bone->rotAdd.y;
        turn.z = bone->rot.z + bone->rotAdd.z;
        turn.w = 0.0f;
        Adjust_theta_vec(&turn.x);
        back.x = 1.0f / scale->x;
        back.y = 1.0f / scale->y;
        back.z = 1.0f / scale->z;
        back.w = 0.0f;
        bone->scaleCalc.x = scale->x * bone->scale.x;
        bone->scaleCalc.y = scale->y * bone->scale.y;
        bone->scaleCalc.z = scale->z * bone->scale.z;
        MtxMulTransVec(bone->mtx, parent, bone->anchor);
        MtxMulScaleVec(bone->mtx, bone->mtx, &back);
        MtxMulRotVec(bone->mtx, bone->mtx, &turn, 0);
        MtxMulScaleVec(bone->mtx, bone->mtx, &bone->scaleCalc);
    }
    if (bone->partFlags & CPARTS_EXTRA_YAW) {
        const float x = bone->mtx[12], y = bone->mtx[13], z = bone->mtx[14];
        float matrix[16] __attribute__((aligned(16)));
        cVec quaternion __attribute__((aligned(16)));
        Quaternion_SetRotationAxis(&quaternion, (cVec*)D_003BD8B0, bone->extraYaw);
        MtxInitRotQuaternion(matrix, &quaternion.x);
        MtxMultiply(bone->mtx, matrix, bone->mtx);
        bone->mtx[12] = x;
        bone->mtx[13] = y;
        bone->mtx[14] = z;
    }
}

/* The lengths of a matrix's axes, and the turn that is left without them. */
static void Split(const float* matrix, float* lengths, float* quaternion) {
    float turn[16] __attribute__((aligned(16)));
    int i;
    memcpy(turn, matrix, sizeof(turn));
    for (i = 0; i < 3; i++) {
        lengths[i] = sqrtf(capVu0LengthSq(&turn[i * 4]));
        sceVu0ScaleVectorXYZ(&turn[i * 4], &turn[i * 4], 1.0f / lengths[i]);
    }
    func_0015A190(quaternion, turn);
}

void func_00156D70(void* to, void* from, void* last, float part) {
    const float *a = from, *b = last;
    float place[3], lengthsA[3], lengthsB[3];
    float turnA[4] __attribute__((aligned(16)));
    float turnB[4] __attribute__((aligned(16)));
    float matrix[16] __attribute__((aligned(16)));
    int i;
    for (i = 0; i < 3; i++) {
        place[i] = a[12 + i] + (b[12 + i] - a[12 + i]) * part;
    }
    Split(a, lengthsA, turnA);
    Split(b, lengthsB, turnB);
    func_0015A6A0(turnA, turnA, turnB, part);
    MtxInitRotQuaternion(matrix, turnA);
    for (i = 0; i < 3; i++) {
        sceVu0ScaleVectorXYZ(&matrix[i * 4], &matrix[i * 4], lengthsA[i] + (lengthsB[i] - lengthsA[i]) * part);
        matrix[12 + i] = place[i];
    }
    memcpy(to, matrix, sizeof(matrix));
}
