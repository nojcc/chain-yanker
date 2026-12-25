/* The parts of Capcom's sound driver on the main processor that the port can't take from the
 * decompilation: functions with no matching code, and those that also do something the port
 * doesn't have. That's sequences, sounds that are streamed from the disc, effects that CRI's
 * library plays, and reverb. */
#include "bindings/sde.h"

#include <stddef.h>
#include <string.h>

#include "bindings/cri.h"
#include "bindings/sde_internal.h"
#include "copy/files.h"
#include "godhand/sndBank.h"
#include "godhand/sndTiming.h"

/* The driver's state. Ps2_AddMemory needs the tables that hold addresses to be aligned. */
SndTiming D_0076A790;
SndBankCmd D_0076A880;
SndBank D_0076DF10[SOUND_BANK_NUM], D_0076EA50[SOUND_BANK_NUM];
void* D_00773250[SOUND_BANK_NUM];
SeqCmd D_0076B9C0[SEQCMD_NUM];
_Alignas(16) SeqLink D_0076C8C0[SEQ_NUM];
_Alignas(16) SeqNode D_0076CF20[SEQ_NUM];
SndVoiceOut D_0076A9C0[64];
SoundVoiceStatus D_0076B1C0[SOUND_VOICE_NUM];

int StoreSoundEntry_3749D8(short a0, void* a1) {
    STAND_IN(StoreSoundEntry_3749D8, ARG(a0), ARG(a1));
    return -1;
}

int func_00374AE0(int id) {
    STAND_IN(func_00374AE0, ARG(id));
    return 0;
}

void SdeSsqHedOpen(short bank, void* hdr, int sysMem, int size) {
    STAND_IN(SdeSsqHedOpen, ARG(bank), ARG(hdr), ARG(sysMem), ARG(size));
}

/* Clears the driver's state. The start of the random numbers and the way to choose a voice are
 * the original's. */
static void Clear(void) {
    memset(&D_0076A790, 0, sizeof(D_0076A790));
    D_0076A790.unk1C = 1;
    D_0076A790.unk20 = 0xD37;
    memset(&D_0076A880, 0, sizeof(D_0076A880));
    memset(D_0076A9C0, 0, sizeof(D_0076A9C0));
    memset(D_0076B1C0, 0, sizeof(D_0076B1C0));
    memset(D_0076EA50, 0, sizeof(D_0076EA50));
    memset(D_00773250, 0, sizeof(D_00773250));
    memset(D_0076DF10, 0, sizeof(D_0076DF10));
    func_00377ED0();
}

void sndDrv_start(void) {
    Ps2_AddMemory(D_0076C8C0, sizeof(D_0076C8C0));
    Ps2_AddMemory(D_0076CF20, sizeof(D_0076CF20));
    Clear();
    SoundDriver_Reset();
}

int func_003758E8(int command) {
    if (command == 2) {
        SoundDriver_Run(D_0076A9C0, D_0076B1C0);
    } else if (command == 3) {
        SoundDriver_SetBank(D_0076A880.bank, (unsigned int)D_0076A880.sysMem, D_0076A880.size);
    }
    return 0;
}

/* Steps the driver once a frame: it reads how the voices are, follows the requests, and makes
 * the next orders. */
void func_00375380(void) {
    D_0076A790.frame++;
    func_00377FA0();
    func_0037C930();
    func_0037CA98();
    func_00386D48();
    func_0037CAE0();
    SdeVoiceOrderMake();
}

/* Sends the orders. The PS2's version also measures how long that takes. */
void func_00375500(void) {
    func_003758E8(2);
}

/* 0 is mono, 1 stereo and 2 surround. */
int SdeSystemOutModeGet(void) {
    return D_0076A790.unk14;
}

void SdeSystemOutModeSet(int mode) {
    ADXT_SetOutputMono(mode == 0);
    D_0076A790.unk14 = mode;
}

int func_00377FA0(void) {
    const unsigned short seed = (unsigned short)D_0076A790.unk20;
    const unsigned int high = (((unsigned int)seed * 3) >> 8) & 0xFF;
    const unsigned int low = (seed + high) & 0xFF;
    const unsigned short next = (unsigned short)(high << 8 | low);
    D_0076A790.unk20 = (short)(next == seed ? seed + 1 : next);
    return (int)low;
}

char* SdeVmngOpenForIss(void* req) {
    const signed char* entry = req;
    const int first = entry[6], last = first + entry[7];
    const signed char priority = entry[8];
    unsigned short flags;
    signed char lowest = 0x7F;
    SeqLink* oldest = NULL;
    int i;
    memcpy(&flags, &entry[0xE], sizeof(flags));
    if (first < 0 || last >= SEQ_NUM) {
        return NULL;
    }
    for (i = first; i <= last; i++) {
        if (D_0076C8C0[i].flags == 0) {
            return (char*)&D_0076C8C0[i];
        }
    }
    for (i = first; i <= last; i++) {
        if ((signed char)D_0076C8C0[i].unk1E < lowest) {
            lowest = (signed char)D_0076C8C0[i].unk1E;
        }
    }
    if (priority < lowest || (priority == lowest && !(flags & 0x20))) {
        return NULL;
    }
    for (i = first; i <= last; i++) {
        SeqLink* link = &D_0076C8C0[i];
        if ((signed char)link->unk1E == lowest && (oldest == NULL || link->age >= oldest->age)) {
            oldest = link;
        }
    }
    if (oldest != NULL) {
        func_0037D8B8(Ps2_Pointer((unsigned int)oldest->node), -1);
    }
    return (char*)oldest;
}

/* The curves of a bank: where they are, from the start of this. */
typedef struct CurveTable {
    int unk00;
    int choices;   /* 4 bytes for each choice of curves: two for stereo, then two for surround */
    int curves[2]; /* the two kinds: how loud, and the other */
} CurveTable;

typedef struct Curve {
    int points; /* from the start of the table */
    unsigned short unk04;
    unsigned short count;
} Curve;

typedef struct Point {
    short distance;
    unsigned short value;
} Point;

static int GetFromCurve(int kind, short distance, const void* ref, unsigned short* out) {
    const char* table;
    const Curve* curve;
    const Point* points;
    const signed char* choice;
    int index, i;
    short bank;
    memcpy(&bank, ref, sizeof(bank));
    table = D_0076DF10[bank].tbl;
    *out = 0;
    if (distance < 0) {
        return -1;
    }
    choice = (const signed char*)table + ((const CurveTable*)(const void*)table)->choices +
             ((const signed char*)ref)[0x1E] * 4;
    index = choice[SdeSystemOutModeGet() == 2 ? kind + 2 : kind];
    if (index < 0) {
        return 1;
    }
    curve = (const Curve*)(const void*)(table + ((const CurveTable*)(const void*)table)->curves[kind]) + index;
    points = (const Point*)(const void*)(table + curve->points);
    if (curve->count == 0) {
        return -1;
    }
    if (distance >= points[curve->count - 1].distance) {
        *out = points[curve->count - 1].value;
        return 0;
    }
    for (i = 0; distance > points[i].distance; i++) {
    }
    if (i == 0 || distance == points[i].distance) {
        *out = points[i].value;
    } else {
        const float width = (float)(points[i].distance - points[i - 1].distance);
        const float drop = (float)(short)(points[i - 1].value - points[i].value);
        *out = (unsigned short)(points[i - 1].value - (int)(drop / width * (float)(distance - points[i - 1].distance)));
    }
    return 0;
}

int func_003781F8(short distance, const void* ref, unsigned short* out) {
    return GetFromCurve(0, distance, ref, out);
}

int func_00378398(short distance, const void* ref, unsigned short* out) {
    return GetFromCurve(1, distance, ref, out);
}

/* How loud each side is for an angle, in surround sound. The table, one pair for each degree up
 * to 360, is in the game's program. */
void func_003780F8(unsigned short angle, float* left, float* right) {
    const float(*sides)[2] = Copy_GetProgramData(0x0045A610, 361 * sizeof(*sides));
    const int isSecondTurn = angle / 360 & 1;
    const int degrees = isSecondTurn ? 360 - angle % 360 : angle % 360;
    *left = *right = 1.0f;
    if (sides != NULL) {
        *left = sides[degrees][0];
        *right = isSecondTurn ? -sides[degrees][1] : sides[degrees][1];
    }
}
