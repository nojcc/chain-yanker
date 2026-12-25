/* Replaces the decompilation's godhand/cSnd.h. A node of music and the sound manager
 * hold pointers to the music's tables in fields that the original gives 4 bytes. The
 * first 0x84 bytes of a node keep the PS2's layout, because the sound layer reads them
 * by offset: the pointers among them are PS2 addresses, for Ps2_Pointer.
 *
 * docs/pointers.csv has the evidence for the corrected fields. */
#ifndef GODHAND_CSND_H
#define GODHAND_CSND_H

#include "godhand/cBgmData.h"
#include "godhand/cOmBase.h"
#include "godhand/vu0.h"

typedef struct cVec cVecQuad __attribute__((aligned(16)));

#define CSND_SE_ENTRY_SHIFT   6
#define CSND_SE_STOP_NUM      8
#define CSND_SE_RECENT_NUM    16
#define CSND_VOICE_NUM        0x40
#define CSND_BGM_NODE_NUM     0x10
#define CSND_SE_ENTRY_NUM     0x34

#define CSND_BGM_FLAG_SUSPEND 0x800
#define CSND_BGM_FLAG_PAUSE   0x1000

typedef struct cSndSeEntry {
    char unk00[0x10];
    int  id;
    char unk14[0x28];
    int  owner;
} cSndSeEntry;

typedef struct cSndSeVoice {
    struct cSndSeVoice *prev;
    struct cSndSeVoice *next;
    short key0;
    short key1;
    unsigned int flags;
    int kind;
    int handle;
    unsigned int stateFlags;
    unsigned int optFlags;
    int delay;
    int pri;
    short idA;
    short idB;
    short curVolL;
    short curVolR;
    short curPitch;
    short curPan;
    short dist;
    char unk36[2];
    void *obj;
    void *part;
    float pos[3];
    float scale;
} cSndSeVoice;

typedef struct cSndSeRecent {
    short a;
    short b;
    int   tick;
} cSndSeRecent;

typedef struct cSndBgmReq {
    int reqNo;
    int state;
    int param;
    unsigned short wordA;
    unsigned short wordB;
} cSndBgmReq;

typedef struct cSndBgmNode {
    char unk00[0x5E];
    unsigned char started;
    unsigned char unk5F;
    unsigned char started60;
    unsigned char unk61;
    char unk62[0x22];
    struct cSndBgmNode *prev;
    struct cSndBgmNode *next;
    int bank;
    int reqNo;
    int state;
    unsigned int flags;
    int param;
    short wordA;
    short wordB;
    int *link;
    int *entry;
    int matchWt;
    int state2;
    int wait;
    cBgmData* data;            /* the music's table, one of cSnd's two */
    int saveWt;
    int prevWt;
    float volume;
    float fadeTime;
    char unkCC[0x10];
} cSndBgmNode;

#define CSND_HEAP_BLK_NUM 0x20
typedef struct cSndMemHeap cSndMemHeap;
typedef struct cSndMemBlk {
    cSndMemHeap *owner;
    struct cSndMemBlk *next;
    struct cSndMemBlk *prev;
    int freeSize;
    int top;
    int base;
    int size;
} cSndMemBlk;

struct cSndMemHeap {
    cSndMemBlk blk[CSND_HEAP_BLK_NUM];
    cSndMemHeap *self;
    int size;
    int base;
    cSndMemHeap *parent;
};

typedef struct cSnd {
    float unk00[3];
    float unk0C[3];
    cSndBgmNode *bgmHead;
    cSndSeVoice *voiceHead;
    struct HitSet *hitSet;
    struct cBgmHit *hit;
    int unk28;
    char unk2C[8];
    cSndSeVoice *voicePool;
    cSndBgmNode *bgmPool;
    cSeData* seEntry;          /* the first in seTable */
    cBgmData* unk40;           /* the first of the two in bgmData */
    int f44;
    int f48;
    char unk4C[0x14];
    float f60;
    float f64;
    float f68;
    float f6C;
    float f70;
    char unk74[0x28];
    float f9C;
    char unkA0[4];
    int fA4;
    char unkA8[4];
    unsigned int flagsAC;
    unsigned int flagsB0;
    char unkB4[0xC];
    cVecQuad listenPos;
    float listenMtx[16];
    int listenMode;
    char unk114[4];
    int curBank;
    int curReq;
    int curWt;
    char unk124[4];
    int f128;
    char unk12C[8];
    int f134;
    int f138;
    int bgmState;
    int seStop[CSND_SE_STOP_NUM];
    cSndSeRecent recent[CSND_SE_RECENT_NUM];
    int recentPos;
    char unk1E4[0xC];
    cSeData seTable[CSND_SE_ENTRY_NUM]; /* the banks of sound effects */
    char bgmData[2 * sizeof(cBgmData)];
    char unkF78[8];
    cSndSeVoice voice[CSND_VOICE_NUM];
    cSndBgmNode node[CSND_BGM_NODE_NUM];
} cSnd;

typedef struct cSndKindEnt {
    unsigned short id;
    char unk02[2];
    int param[5];
} cSndKindEnt;

cSndKindEnt *func_002D0B88(unsigned short id);
int cSnd_BgmReqFromEnemies(void *self);

void func_002C9E78(cSnd *self);

int cSnd_SeCall_2CBA48(cSnd *self, int slot, short key, struct cObj *obj, struct cObj *owner, struct cParts *part, unsigned int a6, int a7);

int cSnd_SeCall_2CB8A0(cSnd *self, int slot, short key1, short idA, short idB, unsigned int a5, int a6);

void cSnd_SeCallGlobal(void *unused, int slot, short key, void *voice);

void cSnd_SeFadeVoicesByKey(cSnd *self, short key, short fade);

void cSnd_SeDetachObj(cSnd *self, void *obj);

void func_002CA690(cSnd *self);

void cSnd_SetBgmState(cSnd *self, int state);

void cSnd_BgmEventStart(cSnd *self, int reqNo, int a2, int a3);

int cSndSeVoice_ckHitSet(cSnd *self, float *pos);

void func_002CB070(cSnd *self);

extern cSnd D_005FEE00;
extern cSndKindEnt D_003C3120;

static __inline__ cSnd *sndSys(void)
{
    return &D_005FEE00;
}

static __inline__ cVec *copyVecArg(cVec *dst, const void *src)
{
    VU0_LQC2_SQC2_MEM(4, dst, src);
    return dst;
}

void cSnd_CalcListenerPanDist(void *self, cVec *pos, short *dist, short *pan);

void cSnd_LoadStartupBanks(cSnd *self);

#endif
