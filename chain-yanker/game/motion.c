/* Motions: they move the bones of a model, frame by frame. The decompilation has no C yet for any of the functions
 * here, or has it in C++, which the translator can't read. So these are the port's own, and they can go once it does.
 * docs/formats.md describes the files. */
#include "game/motion.h"

#include "bindings/vu0.h"
#include "game/model.h"
#include "game/room.h"
#include "godhand/cCollisionSolid.h"
#include "godhand/gameWork.h"
#include "ps2/libc.h"

/* Bits of motionFlags. */
enum {
    MOTION_HOLDS = 0x1, /* the frame is the caller's to change */
    MOTION_MIRRORED = 0x2,
    MOTION_BACKWARDS = 0x4,
    MOTION_ONCE = 0x8,
    MOTION_KEEPS_PLACE = 0x10, /* the first bone stays where it is while the motion goes over */
    MOTION_KEEPS_SPEED = 0x20,
    MOTION_FROM_START = 0x40
};

/* More bits of a bone's partFlags. */
enum {
    BONE_BENDS = 0x2000,       /* the first of a leg's three bones */
    BONE_KEEPS_END = 0x4000,   /* the leg's last bone keeps its own angle */
    BONE_ENDS = 0x8000,        /* the last of the three */
    BONE_IS_STIFF = 0x1000,    /* the leg isn't bent */
    BONE_ALONG_X = 0x30000,    /* the axis that the bone lies along */
    BONE_ALONG_Y = 0x50000,    /*                                   */
    BONE_ALONG_Z = 0x90000,    /*                                   */
    BONE_ANY_AXIS = 0xF0000,   /*                                   */
    BONE_END_MOVED = 0x200000, /* a motion moved the last bone in this frame */
    BONE_MOVED = 0x400000,     /* the same for the first */
    BONE_NOT_MIRRORED = 0x800000,
    BONE_KEEPS_SIDE = 0x3000000
};
#define LARGEST_FLOAT 3.40282347e38f /* what the PS2 gives for a division by zero */
enum { MODEL_HAS_LEGS = 0x20, IK_NO_LIFT = 0x40000000 };

/* What a track changes. */
enum { TRACK_PLACE = 0, TRACK_ANGLE = 3, TRACK_SCALE = 6 };
enum { WHOLE_MODEL = -1, LAST_TRACK = 0x7F, NOT_WALLS = 2, LOOPS = 1 };

typedef struct Track {
    signed char bone;
    unsigned char what; /* and in the high half, the kind */
    unsigned short count;
    unsigned char legs; /* on a leg's first bone: which way it bends */
    char pad[3];
    union {
        unsigned int offset;
        float value;
    } data;
} Track;

typedef struct Motion {
    int name;
    unsigned short frameCount;
    unsigned char trackCount;
    unsigned char flags;
    Track tracks[1];
} Motion;

/* Where a curve is, so that the next frame doesn't have to look for it. */
typedef struct Curve {
    unsigned char kind;
    char pad[3];
    const void* scale;
    const unsigned char* point;
    unsigned short from, to; /* the frames of the points before and after */
    float value[2];          /* of those points */
    float slope[2];
} Curve;

/* A motion's sequence says what happens in its frames. */
typedef struct Sequence {
    char name[4];
    char unk04[4];
    unsigned short speeds, speedCount;
    unsigned short sounds, soundCount;
    unsigned short flags, flagCount;
    unsigned short effects, effectCount;
    char unk18;
    unsigned char speedKind, soundKind, flagKind, effectKind;
} Sequence;
typedef struct SpeedKey {
    unsigned short from, to;
    float rate;
} SpeedKey;
typedef struct FlagKey {
    unsigned short from, to, flags, unk06;
} FlagKey;

/* Fields that the decompilation doesn't name. */
#define AT(type, object, offset) (*(type*)((char*)(object) + (offset)))
#define BONE_LENGTH(bone) AT(float, bone, 0x158) /* up to the leg's next bone */
#define BONE_TO_LEG(bone) AT(cVec, bone, 0x160)  /* a quaternion */
#define BONE_FORWARD(bone) AT(cVec, bone, 0x1A0) /* where its x axis points in that */
#define BONE_LIFT(bone) AT(float, bone, 0x1B0)   /* how far the floor lifts the foot */
#define BONE_CURVE(bone, i) (&AT(Curve, bone, 0x1B4 + 0x20 * (i)))
#define LAST_TURN(self) AT(cVec, self, 0x350)
#define ROOT_SCALE(self) AT(cVec, self, 0x370)
#define LAST_ROOT_SCALE(self) AT(cVec, self, 0x380)
#define ROOT_GROWTH(self) AT(cVec, self, 0x390)
#define LAST_RATE(self) AT(float, self, 0x3A8)
#define LAST_FRAME(self) AT(float, self, 0x41C)
#define CURRENT_SPEEDS(self) AT(const char*, self, 0x418)

extern int D_0041EE40[];         /* the name of the format */
extern cVec D_003BD8A0;          /* the x axis */
extern unsigned char D_00747A09; /* 1 if the game runs at 50 pictures a second */

void func_001595F8(void* object); /* starts the curves of a model */
void RecDecode_readHeader(void* curve, const void* motion, const void* track);
void QuantBox_decodeBounds(void* curve);
int func_002C7F88(const void* sequence); /* says whether it's one */
void func_00150738(float* to, float* a, float* b);
void func_00150778(float* to, float* a, float* b);
void func_001507B8(float* to, float* a, float* b);
void VecRotVec(void* to, void* from, void* rotation, int order);
void Adjust_theta_vec(float* angles);
float Adjust_theta(float angle);
void MtxGetScaleVec(void* to, float* matrix);
void MtxInverse(float* to, float* from);
void MtxInitRotQuaternion(float* to, float* quaternion);
void Quaternion_SetRotationAxis(cVec* to, cVec* axis, float angle);
void func_0015A190(float* quaternion, float* matrix);
cVec* Quat_rotatePoint(cVec* to, cVec* quaternion, cVec* place);
float capVu0Length(void* vector);
float capVu0LengthSq(void* vector);
float capVu0Atan2(float y, float x);
float capVu0Acos(float x);
void capVu0ApplyMatrixXYZ(cVec* to, float* matrix, cVec* from);
void cParts_calcLocal(cParts* bone);
void cModel_aimIkPart(void* model, cParts* bone, cVec* target);

static void CopyPlace(cVec* to, const cVec* from) {
    to->x = from->x;
    to->y = from->y;
    to->z = from->z;
}

static void SetPlace(cVec* to, float x, float y, float z) {
    to->x = x;
    to->y = y;
    to->z = z;
}

/* A turn after another one. The result can be one of them. */
static void Combine(cVec* to, const cVec* a, const cVec* b) {
    const float x = a->y * b->z - a->z * b->y + a->x * b->w + a->w * b->x;
    const float y = a->z * b->x - a->x * b->z + a->y * b->w + a->w * b->y;
    const float z = a->x * b->y - a->y * b->x + a->z * b->w + a->w * b->z;
    to->w = a->w * b->w - a->x * b->x - a->y * b->y - a->z * b->z;
    SetPlace(to, x, y, z);
}

static cVec Difference(const cVec* a, const cVec* b) {
    cVec result = {a->x - b->x, a->y - b->y, a->z - b->z, 0.0f};
    return result;
}

static cParts* Bone(cObjBase* self, int number) {
    return number < self->partNum ? (cParts*)self->children[number] : NULL;
}

/* Curves */

/* Floats of 16 bits have a sign, 6 bits for the exponent and 9 for the rest. */
float func_00156508(unsigned int half) {
    union {
        unsigned int bits;
        float value;
    } result;
    result.bits = (half & 0x8000) << 16 | (((half & 0x7FFF) << 14) + (80u << 23));
    return result.value;
}

/* The same for four. */
void func_00156550(float* to, void* from) {
    const unsigned int* halves = from;
    int i;
    for (i = 0; i < 4; i++) {
        to[i] = func_00156508(halves[i]);
    }
}

/* What a curve is between two points, from their values and slopes. */
static float Between(float a, float b, float slopeA, float slopeB, float part) {
    const float square = part * part, cube = square * part;
    const float toB = square * 3.0f - (cube + cube);
    return a * ((cube + cube) - square * 3.0f) + a + b * toB + slopeA * ((cube - square) - square + part) +
           slopeB * (cube - square);
}

/* A curve in bytes: func_00158CD0. */
static float ValueInBytes(const unsigned char* data, int count, float frame) {
    const unsigned short* halves = (const unsigned short*)data;
    const unsigned char* point = data + 12;
    const float low = func_00156508(halves[0]), unit = func_00156508(halves[1]);
    float to = 0.0f;
    int i;
    for (i = 0; i < count; i++, point += 4) {
        const float from = to;
        to += (float)point[0];
        if (to == frame || (i == 0 && to > frame)) {
            return (float)point[1] * unit + low;
        }
        if (to > frame) {
            return Between((float)point[-3] * unit + low, (float)point[1] * unit + low,
                           (float)point[-1] * func_00156508(halves[5]) + func_00156508(halves[4]),
                           (float)point[2] * func_00156508(halves[3]) + func_00156508(halves[2]),
                           (frame - from) / (to - from));
        }
    }
    return (float)point[-3] * unit + low;
}

/* A curve in shorts: func_00158FC8. */
static float ValueInShorts(const unsigned char* data, int count, float frame) {
    const float* scale = (const float*)data;
    const unsigned short* point = (const unsigned short*)(data + 24);
    int i;
    for (i = 0; i < count; i++, point += 4) {
        const float to = (float)point[0];
        if (to == frame || (i == 0 && to > frame)) {
            return (float)point[1] * scale[1] + scale[0];
        }
        if (to > frame) {
            const float from = (float)point[-4];
            return Between((float)point[-3] * scale[1] + scale[0], (float)point[1] * scale[1] + scale[0],
                           (float)point[-1] * scale[5] + scale[4], (float)point[2] * scale[3] + scale[2],
                           (frame - from) / (to - from));
        }
    }
    return (float)point[-3] * scale[1] + scale[0];
}

/* The value of a track in any frame. */
static float Value(const Motion* motion, const Track* track, float frame) {
    const unsigned char* data = (const unsigned char*)motion + track->data.offset;
    switch (track->what >> 4) {
    case 0:
        return track->data.value;
    case 1:
        return ValueInBytes(data, track->count, frame);
    case 3:
        return ValueInShorts(data, track->count, frame);
    case 2:
    case 6:
        return 0.0f;
    default:
        Room_LogMissing("motions with curves of other kinds");
        return 0.0f;
    }
}

/* The same, for a frame that is mostly soon after the last one. The angles use this. It's func_00159AD0. */
static float FollowCurve(Curve* curve, const Motion* motion, const Track* track, float frame) {
    int next = 0;
    int hasMoved = 0;
    if (curve->kind == 0) {
        return curve->value[0];
    }
    if (frame >= 0.0f) {
        next = (int)frame;
        if ((float)next != frame) {
            next++;
        }
    }
    if (frame < (float)curve->from) {
        RecDecode_readHeader(curve, motion, track);
    }
    while (curve->to < next) {
        curve->from = curve->to;
        if (curve->kind == 1) {
            curve->point += 4;
            curve->to += curve->point[0];
        } else if (curve->kind == 3) {
            curve->point += 8;
            curve->to = *(const unsigned short*)curve->point;
        } else if (curve->kind == 5) {
            curve->point += 16;
            curve->to = *(const unsigned short*)curve->point;
        } else {
            break;
        }
        hasMoved = 1;
    }
    if (hasMoved) {
        QuantBox_decodeBounds(curve);
    }
    if ((float)curve->from == frame) {
        return curve->value[0];
    }
    if ((float)curve->to == frame) {
        return curve->value[1];
    }
    return Between(curve->value[0], curve->value[1], curve->slope[0], curve->slope[1],
                   (frame - (float)curve->from) / (float)(curve->to - curve->from));
}

/* Where the bones are */

/* The next track, if it changes this of the bone. They're in the order of the bones, then of what they change. */
static const Track* Take(const Track** next, int bone, int what) {
    const Track* track = *next;
    if (track->bone != bone || (track->what & 0xF) != what) {
        return NULL;
    }
    ++*next;
    return track;
}

static void PoseWholeModel(cObjBase* self, const Motion* motion, const Track** next, float frame) {
    const int isMirrored = (self->motionFlags & MOTION_MIRRORED) != 0;
    int i;
    for (i = 0; i < 3; i++) {
        const Track* track = Take(next, WHOLE_MODEL, TRACK_PLACE + i);
        (&self->unk310.x)[i] = track != NULL ? FollowCurve(BONE_CURVE(self, i), motion, track, frame) : 0.0f;
    }
    if (isMirrored) {
        self->unk310.x = -self->unk310.x;
    }
    for (i = 0; i < 3; i++) {
        const Track* track = Take(next, WHOLE_MODEL, TRACK_ANGLE + i);
        self->quat[i] = track != NULL ? Value(motion, track, frame) : 0.0f;
    }
    for (i = 0; i < 3; i++) {
        const Track* track = Take(next, WHOLE_MODEL, TRACK_SCALE + i);
        (&ROOT_SCALE(self).x)[i] = track != NULL ? Value(motion, track, frame) : 1.0f;
    }
}

static void PoseBone(cObjBase* self, int number, const Motion* motion, const Track** next, float frame) {
    cParts* bone = Bone(self, number);
    const int isMirrored = (self->motionFlags & MOTION_MIRRORED) && bone->link != NULL;
    const int isOther = isMirrored && !(bone->partFlags & BONE_NOT_MIRRORED);
    const int turnsOver = isOther && !(bone->partFlags & BONE_KEEPS_SIDE);
    int i;
    if (bone->partFlags & BONE_BENDS) {
        bone->partFlags |= BONE_MOVED;
    }
    if (bone->partFlags & BONE_ENDS) {
        bone->partFlags |= BONE_END_MOVED;
    }
    if (isOther) {
        bone = bone->link;
    }
    bone->partFlags &= ~CPARTS_MOTION_SET;
    if (bone->partFlags & CPARTS_NO_MOTION) {
        while ((*next)->bone == number) {
            ++*next;
        }
        return;
    }
    for (i = 0; i < 3; i++) {
        const Track* track = Take(next, number, TRACK_PLACE + i);
        if (bone->partFlags & CPARTS_NO_MOTION_POS) {
            continue;
        }
        if (track != NULL) {
            const float value = Value(motion, track, frame);
            (&bone->anchor->x)[i] = i == 0 && isOther ? -value : value;
            bone->partFlags |= CPARTS_MOTION_SET;
        } else if (self->blend > 0.0f && !(bone->partFlags & CPARTS_NO_BLEND)) {
            (&bone->anchor->x)[i] = (&bone->trans.x)[i];
        }
    }
    for (i = 0; i < 3; i++) {
        const Track* track = Take(next, number, TRACK_ANGLE + i);
        if (bone->partFlags & CPARTS_NO_MOTION_ROT) {
            continue;
        }
        if (track != NULL) {
            const float value = FollowCurve(BONE_CURVE(bone, i), motion, track, frame);
            (&bone->rot.x)[i] = i != 0 && turnsOver ? -value : value;
            bone->partFlags |= CPARTS_MOTION_SET;
        } else if (bone->partFlags & CPARTS_ZERO_UNKEYED_ROT) {
            (&bone->rot.x)[i] = 0.0f;
        }
    }
    for (i = 0; i < 3; i++) {
        const Track* track = Take(next, number, TRACK_SCALE + i);
        if (track != NULL && !(bone->partFlags & CPARTS_NO_MOTION_SCALE)) {
            (&bone->scale.x)[i] = Value(motion, track, frame);
            bone->partFlags |= CPARTS_MOTION_SET;
        }
    }
}

/* Puts the bones where the motion has them in its current frame. */
void func_00158328(cObjBase* self) {
    const Motion* motion = (const Motion*)self->motion;
    const Track* next = motion->tracks;
    int i;
    PoseWholeModel(self, motion, &next, self->motionFrame);
    Adjust_theta_vec(self->quat);
    if (self->motionFlags & MOTION_MIRRORED) {
        self->quat[1] = -self->quat[1];
        self->quat[2] = -self->quat[2];
    }
    for (i = 0; i < self->partNum; i++) {
        PoseBone(self, i, motion, &next, self->motionFrame);
    }
}

/* Puts the bones where the model's file has them. */
void func_00158198(cObjBase* self) {
    cParts* bone = self->next;
    const cModelScript* script = (const cModelScript*)self->script;
    const int* info;
    const cPartEntry* entry;
    if (bone == NULL) {
        return;
    }
    info = (const int*)((const char*)script + script->meshOfs[0]);
    {
        const cScrHeader* mesh = (const cScrHeader*)((const char*)info + info[0]);
        entry = (const cPartEntry*)((const char*)mesh + mesh->partOfs);
    }
    for (; bone != NULL; bone = bone->next, entry++) {
        if (bone->partFlags & CPARTS_NO_MOTION) {
            continue;
        }
        if (!(bone->partFlags & CPARTS_NO_MOTION_POS)) {
            SetPlace(&bone->trans, entry->pos[0], entry->pos[1], entry->pos[2]);
            CopyPlace(bone->anchor, &bone->trans);
        }
        if (!(bone->partFlags & CPARTS_NO_MOTION_ROT)) {
            SetPlace(&bone->rot, 0.0f, 0.0f, 0.0f);
        }
        if (!(bone->partFlags & CPARTS_NO_MOTION_SCALE)) {
            SetPlace(&bone->scale, 1.0f, 1.0f, 1.0f);
        }
    }
}

/* Legs */

static cVec UnitOf(cVec* vector) {
    const float length = capVu0Length(vector);
    cVec result = {0.0f, 0.0f, 0.0f, 1.0f};
    if (length > 0.0f) {
        const float part = 1.0f / length;
        SetPlace(&result, vector->x * part, vector->y * part, vector->z * part);
        result.w = vector->w;
    }
    return result;
}

static cVec UnitAcross(const cVec* a, const cVec* b) {
    cVec across __attribute__((aligned(16)));
    SetPlace(&across, a->y * b->z - a->z * b->y, a->z * b->x - a->x * b->z, a->x * b->y - a->y * b->x);
    across.w = 0.0f;
    return UnitOf(&across);
}

static void QuaternionOfAxes(cVec* to, const cVec* x, const cVec* y, const cVec* z) {
    float matrix[16] __attribute__((aligned(16)));
    memset(matrix, 0, sizeof(matrix));
    CopyPlace((cVec*)&matrix[0], x);
    CopyPlace((cVec*)&matrix[4], y);
    CopyPlace((cVec*)&matrix[8], z);
    matrix[15] = 1.0f;
    func_0015A190(&to->x, matrix);
}

/* The turn that has z along one direction and y as near as it can be to another. */
void Quaternion_SetCoordinateRotationZ(cVec* to, cVec* z, cVec* up) {
    const cVec x = UnitAcross(up, z);
    const cVec y = UnitAcross(z, &x);
    QuaternionOfAxes(to, &x, &y, z);
}

/* The same with x as near as it can be. */
void func_0015ABA0(cVec* to, cVec* nearX, cVec* z) {
    const cVec y = UnitAcross(z, nearX);
    const cVec x = UnitAcross(&y, z);
    QuaternionOfAxes(to, &x, &y, z);
}

/* Measures one of a leg's bones, in the pose that the model is made in. */
static cVec MeasureBone(cObjBase* self, cParts* bone, const cParts* next) {
    cVec along __attribute__((aligned(16))) = Difference(&next->invPos, &bone->invPos);
    func_001507B8(&along.x, &along.x, &self->scale.x);
    BONE_LENGTH(bone) = sqrtf(capVu0LengthSq(&along));
    return along;
}

static cVec BendDirection(int kind) {
    cVec result = {0.0f, 0.0f, 0.0f, 1.0f};
    const float side = kind == 2 || kind == 3 || kind == 6 ? -1.0f : 1.0f;
    if (kind == 3 || kind == 4) {
        result.x = side;
    } else if (kind == 5 || kind == 6) {
        result.y = side;
    } else {
        result.z = side;
    }
    return result;
}

/* Finds the legs that the motion wants to be bent, and measures them. */
void func_00152448(float* ik, cObjBase* self, const Motion* motion) {
    int i;
    ik[0] = 1.0f;
    self->objFlags &= ~MODEL_HAS_LEGS;
    for (i = 0; i < self->partNum; i++) {
        cParts* bone = Bone(self, i);
        BONE_LENGTH(bone) = 0.0f;
        bone->partFlags &= ~(CPARTS_NO_LOCAL | BONE_BENDS | BONE_KEEPS_END | BONE_ENDS | BONE_ANY_AXIS | BONE_MOVED);
    }
    for (i = 0; i < self->partNum; i++) {
        cParts* upper = Bone(self, i);
        cParts* lower = upper->next;
        cParts* end = lower != NULL ? lower->next : NULL;
        const Track* track = motion->tracks;
        cVec along, up __attribute__((aligned(16))), line __attribute__((aligned(16)));
        cVec turn __attribute__((aligned(16))), axis __attribute__((aligned(16)));
        float part;
        while (track->bone != i && track->bone != LAST_TRACK) {
            track++;
        }
        if (track->bone != i || track->legs == 0 || end == NULL) {
            continue;
        }
        self->objFlags |= MODEL_HAS_LEGS;
        upper->partFlags |= BONE_BENDS | BONE_KEEPS_END;
        end->partFlags |= BONE_ENDS;
        along = MeasureBone(self, upper, lower);
        MeasureBone(self, lower, end);
        if (along.y == 0.0f && along.z == 0.0f) {
            upper->partFlags |= BONE_ALONG_X;
        } else if (along.x == 0.0f && along.z == 0.0f) {
            upper->partFlags |= BONE_ALONG_Y;
        } else if (along.x == 0.0f && along.y == 0.0f) {
            upper->partFlags |= BONE_ALONG_Z;
        }
        /* The turn back from where the leg points and bends to how the bone itself is turned */
        up = BendDirection(track->legs);
        line = Difference(&upper->invPos, &end->invPos);
        line = UnitOf(&line);
        Quaternion_SetCoordinateRotationZ(&turn, &line, &up);
        part = 1.0f / (turn.x * turn.x + turn.y * turn.y + turn.z * turn.z + turn.w * turn.w);
        SetPlace(&turn, -turn.x * part, -turn.y * part, -turn.z * part);
        turn.w *= part;
        BONE_TO_LEG(upper) = turn;
        axis = D_003BD8A0;
        Quat_rotatePoint(&axis, &turn, &axis);
        CopyPlace(&BONE_FORWARD(upper), &axis);
    }
}

static float Limit(float value, float least, float most) {
    return value < least ? least : value > most ? most : value;
}

/* Turns two bones so that the second ends where the third one is. */
static void func_00153158(cParts* upper, cParts* lower, cParts* end) {
    cVec line __attribute__((aligned(16))) = Difference(upper->pos, end->pos);
    const float length = sqrtf(capVu0LengthSq(&line));
    const float a = BONE_LENGTH(upper), b = BONE_LENGTH(lower);
    float upperAngle = 0.0f, lowerAngle = 0.0f;
    cVec axis __attribute__((aligned(16))) = D_003BD8A0;
    cVec side __attribute__((aligned(16)));
    cVec turn __attribute__((aligned(16)));
    cVec bend __attribute__((aligned(16)));
    cVec place;
    if (length < a + b) {
        /* A triangle with these three sides */
        const float squareA = a * a, squareB = b * b, square = length * length;
        const float cosA = (squareA + square - squareB) / ((a + a) * length);
        const float cosB = (square + squareB - squareA) / ((length + length) * b);
        upperAngle = capVu0Acos(Limit(cosA, -1.0f, 1.0f));
        lowerAngle = capVu0Acos(Limit(cosB, -1.0f, 1.0f));
    }
    Quat_rotatePoint(&axis, &BONE_TO_LEG(upper), &axis);
    capVu0ApplyMatrixXYZ(&side, upper->mtx, &axis);
    side = UnitOf(&side);
    line = Difference(end->pos, upper->pos);
    line = UnitOf(&line);
    func_0015ABA0(&turn, &side, &line);
    Combine(&turn, &turn, &BONE_TO_LEG(upper));
    CopyPlace(&place, upper->pos);
    Quaternion_SetRotationAxis(&bend, &axis, -upperAngle);
    Combine(&bend, &turn, &bend);
    MtxInitRotQuaternion(upper->mtx, &bend.x);
    CopyPlace(upper->pos, &place);
    Quaternion_SetRotationAxis(&bend, &axis, lowerAngle);
    Combine(&bend, &turn, &bend);
    MtxInitRotQuaternion(lower->mtx, &bend.x);
    sceVu0ApplyMatrix(&lower->pos->x, upper->mtx, &lower->anchor->x);
}

/* The angles of a matrix that turns around x, then y, then z. It's func_00147C88, which also
 * has the other orders. */
static void AnglesOf(cVec* to, float* matrix) {
    cVec scale __attribute__((aligned(16)));
    float x, y, sine;
    MtxGetScaleVec(&scale, matrix);
    x = capVu0Atan2(matrix[6] / scale.y, matrix[10] / scale.z);
    sine = Limit(-matrix[2] / scale.x, -1.0f, 1.0f);
    y = capVu0Atan2(sine, sqrtf(1.0f - sine * sine));
    SetPlace(to, x, y, capVu0Atan2(matrix[1] / scale.x, matrix[0] / scale.x));
    to->w = 1.0f;
}

/* Makes a bone's own matrix from where it is in the world. */
static void FindLocal(cParts* bone) {
    float back[16] __attribute__((aligned(16)));
    sceVu0InversMatrix(back, bone->parent->mtx);
    sceVu0MulMatrix(bone->mtxLocal, back, bone->mtx);
}

/* The same, but the bone keeps its place in its parent. */
static void FindAngles(cParts* bone) {
    cVec place;
    CopyPlace(&place, bone->anchor);
    FindLocal(bone);
    CopyPlace(bone->anchor, &place);
    AnglesOf(&bone->rot, bone->mtxLocal);
    cParts_calcLocal(bone);
}

/* Puts a foot on the floor if that's higher than where the motion has it. */
static void LiftFoot(const float* ik, cObjBase* self, cParts* upper, cParts* end, float speed, cVec* foot) {
    const cParts* lower = upper->next;
    const float size = self->scale.y;
    const float height = end->anchor->y;
    cVec hit = *foot, above = *foot, below = *foot;
    int isHit;
    above.y = self->pos->y + (BONE_LENGTH(upper) + BONE_LENGTH(lower)) * 0.6f;
    below.y = self->pos->y - (ik[0] * lower->scaleCalc.y + height * size);
    isHit = ChkLine(&above, &below, &hit, NULL, NOT_WALLS, 0, 0, 0, 0, 0, 0, 0, 1);
    if (self->unk258 & IK_NO_LIFT) {
        foot->y = hit.y;
        BONE_LIFT(upper) = 0.0f;
    } else {
        float step = hit.y - foot->y + height * size - BONE_LIFT(upper);
        if ((speed < 0.0f ? -speed : speed) <= 0.01f) {
            step *= step >= 0.0f ? 0.28f : 0.7f;
        }
        BONE_LIFT(upper) += Limit(step, -0.3f, 0.15f);
        foot->y += BONE_LIFT(upper) - height * size;
    }
    if (isHit && foot->y < foot->y + height) {
        foot->y += height * size;
    }
}

void IK_InverseKinematics(void* ik, void* object) {
    cObjBase* self = object;
    const float speed = self->pos->y - self->posA.y;
    cParts* upper;
    for (upper = self->next; upper != NULL; upper = upper->next) {
        cParts *lower, *end;
        cVec foot __attribute__((aligned(16)));
        if ((upper->partFlags & (BONE_BENDS | BONE_IS_STIFF | BONE_MOVED)) != (BONE_BENDS | BONE_MOVED)) {
            continue;
        }
        upper->partFlags &= ~BONE_MOVED;
        lower = upper->next;
        end = lower->next;
        if (end->partFlags & BONE_END_MOVED) {
            sceVu0ApplyMatrix(&foot.x, self->mtx, &end->anchor->x);
        } else {
            foot = *(upper->partFlags & BONE_KEEPS_END ? end->next : end)->pos;
        }
        if (self->unk258 >= 0) {
            LiftFoot(ik, self, upper, end, speed, &foot);
        }
        if (upper->partFlags & BONE_KEEPS_END) {
            cModel_aimIkPart(self, end, &foot);
        } else {
            sceVu0MulMatrix(end->mtx, self->mtx, end->mtxLocal);
            CopyPlace(end->pos, &foot);
            FindLocal(end);
        }
        func_00153158(upper, lower, end);
        FindAngles(upper);
        FindAngles(lower);
        if (upper->partFlags & BONE_KEEPS_END) {
            cVec place __attribute__((aligned(16))) = Difference(&lower->invPos, &end->invPos);
            place.w = 1.0f;
            sceVu0ApplyMatrix(&place.x, end->parent->mtx, &place.x);
            CopyPlace(end->pos, &place);
            end->pos->w = 1.0f;
            FindLocal(end);
            AnglesOf(&end->rot, end->mtxLocal);
            cParts_calcLocal(end);
        } else {
            FindLocal(end);
        }
        end->partFlags &= ~BONE_END_MOVED;
        if (upper->partFlags & BONE_KEEPS_END) {
            cParts_calcLocal(end->next);
            func_001501D0(end->next, self->objFlags);
        }
    }
}

/* Playing them */

static int IsMotion(const void* motion) {
    return motion != NULL && *(const int*)motion == D_0041EE40[0];
}

static float GameSpeed(void) {
    return D_007474A0.unk569 == 1 ? D_007474A0.timeScale * 0.5f : D_007474A0.timeScale;
}

/* What the sequence has for this frame: the speed of the motion, and flags for the object. The original also plays its
 * sounds and effects. */
void Motion_seq_ctr(cObjBase* self, const Sequence* sequence) {
    const float frame = self->motionFrame;
    float step;
    int i;
    if (sequence == NULL) {
        return;
    }
    if (!(self->motionFlags & MOTION_KEEPS_SPEED)) {
        const SpeedKey* key = (const SpeedKey*)((const char*)sequence + sequence->speeds);
        if (CURRENT_SPEEDS(self) != (const char*)key) {
            CURRENT_SPEEDS(self) = (const char*)key;
            memset(self->unk410, 0, 8);
        }
        if (sequence->speedCount != 0) {
            self->motionRate = 1.0f;
        }
        for (i = 0; i < sequence->speedCount && sequence->speedKind == 1; i++, key++) {
            if ((float)key->from <= frame && frame < (float)key->to) {
                self->motionRate = key->rate;
            }
        }
    }
    if (sequence->soundCount != 0) {
        Room_LogMissing("the sounds of motions");
    }
    step = self->motionStep * LAST_RATE(self) * GameSpeed();
    self->seqFlags = 0;
    if (sequence->flagKind == 1) {
        const FlagKey* key = (const FlagKey*)((const char*)sequence + sequence->flags);
        for (i = 0; i < sequence->flagCount; i++, key++) {
            const float from = (float)key->from, to = (float)key->to;
            /* Also if a step went past it */
            if ((from <= frame && frame <= to) || (frame <= to && to + step < frame) ||
                (from <= frame && frame < from + step)) {
                self->seqFlags |= key->flags;
            }
        }
    }
    if (sequence->effectCount != 0) {
        Room_LogMissing("the effects of motions");
    }
    self->seqEffectNum = 0;
    LAST_FRAME(self) = frame;
    LAST_RATE(self) = self->motionRate;
}

/* Keeps where each bone is in its parent, for the motion to go over from. */
static void KeepPose(cObjBase* self) {
    int i;
    for (i = 0; i < self->partNum; i++) {
        cParts* bone = Bone(self, i);
        const cParts* turned = bone;
        float back[16] __attribute__((aligned(16)));
        while (turned != NULL && !(turned->partFlags & CPARTS_EXTRA_YAW)) {
            turned = turned->parent;
        }
        if (turned != NULL) {
            bone->partFlags &= ~CPARTS_EXTRA_YAW;
            func_001501D0(bone, self->objFlags);
            bone->partFlags |= CPARTS_EXTRA_YAW;
        }
        MtxInverse(back, bone->parent->mtx);
        sceVu0MulMatrix(bone->mtxBind, back, bone->mtx);
    }
}

int setMotionInfo(cObjBase* self, char* motion, struct SEQ_DATA_HEADER_1* sequence, unsigned int blend, float step,
                  float start, unsigned short flags) {
    const Motion* data = (const Motion*)motion;
    float length = (float)blend;
    self->motion = motion;
    self->motionFrame = flags & MOTION_BACKWARDS ? (float)(data->frameCount - 1) - start : start;
    self->motionFlags = flags;
    self->motionRate = 1.0f;
    self->motionStep = flags & MOTION_BACKWARDS ? -step : step;
    if (D_00747A09 == 1) {
        length += length;
    }
    self->seqSkip = 0;
    self->blendLeft = self->blendLen = length;
    self->seqData = func_002C7F88(sequence) ? sequence : NULL;
    SetPlace(&self->unk310, 0.0f, 0.0f, 0.0f);
    SetPlace(&self->unk320, 0.0f, 0.0f, 0.0f);
    SetPlace(&self->nullSpeed, 0.0f, 0.0f, 0.0f);
    memset(self->quat, 0, 3 * sizeof(float));
    memcpy(&LAST_TURN(self), self->quat, sizeof(self->quat));
    SetPlace(&self->nullRotSpeed, 0.0f, 0.0f, 0.0f);
    if (blend == 0) {
        self->blend = 0.0f;
    } else {
        KeepPose(self);
        self->blend = 1.0f;
    }
    func_00158198(self);
    if (!IsMotion(motion)) {
        return 0;
    }
    func_001595F8(self);
    if (step <= start) {
        const Track* next = data->tracks;
        PoseWholeModel(self, data, &next, start - step);
    }
    if (flags & MOTION_FROM_START) {
        CopyPlace(&self->unk320, &self->unk310);
    }
    func_00152448((float*)self->ik, self, data);
    return 1;
}

/* How far the whole model moved, turned and grew since the last frame. */
static void FindSpeed(cObjBase* self) {
    cVec turn __attribute__((aligned(16)));
    memcpy(&turn, self->quat, sizeof(turn));
    turn.y = -turn.y;
    SetPlace(&self->nullSpeed, self->unk310.x - self->unk320.x, self->unk310.y - self->unk320.y,
             self->unk310.z - self->unk320.z);
    CopyPlace(&self->unk320, &self->unk310);
    VecRotVec(&self->nullSpeed, &self->nullSpeed, &turn, 0);
    SetPlace(&self->nullRotSpeed, self->quat[0] - LAST_TURN(self).x, self->quat[1] - LAST_TURN(self).y,
             self->quat[2] - LAST_TURN(self).z);
    Adjust_theta_vec(&self->nullRotSpeed.x);
    memcpy(&LAST_TURN(self), self->quat, sizeof(self->quat));
    SetPlace(&ROOT_GROWTH(self), ROOT_SCALE(self).x - LAST_ROOT_SCALE(self).x,
             ROOT_SCALE(self).y - LAST_ROOT_SCALE(self).y, ROOT_SCALE(self).z - LAST_ROOT_SCALE(self).z);
    CopyPlace(&LAST_ROOT_SCALE(self), &ROOT_SCALE(self));
}

int moveMotion(void* object) {
    cObjBase* self = object;
    const Motion* motion = (const Motion*)self->motion;
    float step, last;
    int isAtEnd, isHeld;
    if (motion == NULL) {
        return 0;
    }
    if (!IsMotion(motion)) {
        return 1;
    }
    Motion_seq_ctr(self, (const Sequence*)self->seqData);
    step = self->motionStep * self->motionRate * GameSpeed();
    if ((self->motionFlags & MOTION_KEEPS_PLACE) && self->blendLeft > 0.0f) {
        cParts* first = Bone(self, 0);
        if (first != NULL) {
            func_00150778(&first->anchor->x, &first->anchor->x, &self->unk310.x);
        }
        SetPlace(&self->unk310, 0.0f, 0.0f, 0.0f);
    }
    self->blendLeft = self->blendLeft - step < 0.0f ? 0.0f : self->blendLeft - step;
    func_00158328(self); /* still with the last frame's blend */
    if (self->blendLeft <= 0.0f) {
        self->blend = 0.0f;
    } else if (self->blendLen == 0.0f) {
        self->blend = LARGEST_FLOAT; /* a motion that goes backwards adds to blendLeft */
    } else {
        self->blend = self->blendLeft / self->blendLen;
    }
    if (self->motionFlags & MOTION_KEEPS_PLACE) {
        cParts* first = Bone(self, 0);
        if (first != NULL) {
            func_00150738(&first->anchor->x, &first->anchor->x, &self->unk310.x);
        }
        SetPlace(&self->unk310, 0.0f, 0.0f, 0.0f);
    }
    FindSpeed(self);
    isHeld = self->motionFlags & MOTION_HOLDS;
    if (!isHeld) {
        self->motionFrame += step;
        if (step == 1.0f) {
            self->motionFrame = (float)(int)(self->motionFrame + 0.0001f);
        }
    }
    last = (float)(motion->frameCount - 1);
    if (self->motionFlags & MOTION_BACKWARDS) {
        isAtEnd = isHeld ? self->motionFrame < 0.0f : self->motionFrame <= 0.0f;
    } else {
        isAtEnd = last < self->motionFrame;
    }
    if (!isAtEnd) {
        return 0;
    }
    if ((motion->flags & LOOPS) && !(self->motionFlags & MOTION_ONCE)) {
        if (self->motionFlags & MOTION_BACKWARDS) {
            self->motionFrame = last - self->motionRate * GameSpeed();
        } else {
            self->motionFrame = Limit(self->motionFrame - last, 0.0f, last);
        }
        SetPlace(&self->unk320, 0.0f, 0.0f, 0.0f);
        SetPlace(&LAST_TURN(self), 0.0f, 0.0f, 0.0f);
    } else {
        self->motionFrame = self->motionFlags & MOTION_BACKWARDS ? 0.0f : last;
    }
    if (self->seqSkip < 0xFF) {
        self->seqSkip++;
    }
    return 1;
}
