/* Replaces the decompilation's godhand/seqNode.h. The sound driver reads its tables by offset,
 * so the two pointers between them have to fit in 4 bytes: they're PS2 addresses, for
 * Ps2_Pointer.
 *
 * docs/pointers.csv has the evidence for the corrected fields. */
#ifndef GODHAND_SEQNODE_H
#define GODHAND_SEQNODE_H

typedef struct SeqRange {
    char unk00[0x18];
    short min;
    short max;
} SeqRange;

typedef struct SeqTimer {
    short f30;
    short f32;
    short unk34;
    short f36;
} SeqTimer;

typedef struct SeqNode {
    unsigned short flags;
    short id;
    char unk04;
    unsigned char kind;
    unsigned short sub;
    int parent; /* the SeqLink that it belongs to */
    int busy;
    int owner;
    int unk14;
    unsigned short unk18;
    unsigned short unk1A;
    unsigned short unk1C;
    unsigned short unk1E;
    unsigned short unk20;
    unsigned short unk22;
    char unk24[0x30 - 0x24];
    SeqTimer timer;
    char unk38[0x3E - 0x38];
    unsigned short weight; /* high byte is the update weight */
    short unk40;
    short angle; /* degrees */
    short pan;   /* 0..0x7F, 0x40 is centre */
    char unk46[0x4A - 0x46];
    unsigned short unk4A;
    unsigned short unk4C;
    unsigned short unk4E;
} SeqNode;

typedef struct SeqLink {
    unsigned short flags;
    short id;
    char unk04;
    unsigned char kind;
    char unk06[2];
    int node;         /* its SeqNode */
    unsigned int age; /* frames alive, saturates at 0xFFFFFFFF */
    int owner;
    char unk14[0x1E - 0x14];
    char unk1E;
    char unk1F;
} SeqLink;

/* A queued sound request (0x50 bytes, 48 of them at D_0076B9C0). */
typedef struct SeqCmd {
    unsigned short used; /* nonzero while queued */
    short id;            /* pool index */
    int owner;
    char unk08[4];
    unsigned char flags; /* SEQCMD_F_* */
    unsigned char mask;
    short all; /* -1 when cleared */
    short arg;
    short link; /* -1 when cleared */
    char unk14[0x20 - 0x14];
    short req; /* sound id; the channel allocators take the record from here */
    char unk22[4];
    signed char voice; /* voice kind SdeVregOpen allocates */
    char unk27[0x48 - 0x27];
    unsigned short seqArg;
    char unk4A[0x50 - 0x4A];
} SeqCmd;

#define SEQCMD_M_ALT 0x01      /* mask: take the channel from SdeVmngOpenForIss */
#define SEQCMD_M_SEQUENCE 0x08 /* mask: the request plays a sequence */

#define SEQCMD_F_STOP 0x10 /* a stop request rather than a start */
#define SEQCMD_NUM 48

extern SeqCmd D_0076B9C0[SEQCMD_NUM];
extern int vexeCmdExec(SeqCmd* c);
extern void SdeVoiceExecute(void);
extern int func_0037BF10(SeqCmd* h);

/* A sound voice node: its work and the method table it dispatches through. */
typedef struct SndVoiceNode {
    char unk00[0x80];
    struct cVtEnt* vt;
} SndVoiceNode;

extern SndVoiceNode D_0076A600[3];

/* A sound channel (0xA0 bytes); flags is nonzero while it is in use. */
typedef struct SndCh {
    unsigned short flags;
    char unk02[2];
    int unk04;
    unsigned short unk08;
    unsigned short unk0A;
    unsigned short unk0C;
    unsigned char unk0E;
    unsigned char unk0F;
    char unk10[2];
    unsigned short unk12;
    unsigned short kind; /* indexes the channel handler table */
    short unk16;
    char unk18[0x78 - 0x18];
    int unk78[6];
    char unk90[0x10];
} SndCh;

extern SndCh D_0076E910[];

/* Per-SPU2-core state (two cores, 0x20 bytes each). */
typedef struct SndCore {
    unsigned short used;
    char unk02[2];
    unsigned short volL;
    unsigned short volR;
    unsigned short unk08;
    unsigned short unk0A;
    int effEnd; /* end of the core's effect area in SPU2 RAM */
    int handle;
    short core;
    char unk16[0x20 - 0x16];
} SndCore;

extern SndCore D_0076A7D4[2];
extern int func_00374AE0(int id);
extern void sdeEfxWorkClear(void);

/* One voice in the output block posted to the sound driver (0x20 bytes, 64 of them). */
typedef struct SndVoiceOut {
    unsigned short flags;
    unsigned char b2;
    unsigned char b3;
    int w4;
    int w8;
    unsigned short hC, hE, h10, h12, h14, h16, h18, h1A, h1C;
    char pad1E[2];
} SndVoiceOut;

extern SndVoiceOut D_0076A9C0[64];
#define SEQ_NUM 51

extern SeqLink D_0076C8C0[SEQ_NUM];
extern SeqNode D_0076CF20[SEQ_NUM];

/* Take a free voice node of the given kind with the selected allocator; 0 when none is free. */
extern SeqNode* SdeVregOpen(int kind);
extern void SdeVmngClose(SeqNode* n);
extern void SdeVregClose(SeqNode* n);
extern void func_0037D820(SeqNode* n);
extern void func_0037D8B8(SeqNode* n, short arg);
extern void SdeFadeSpdSet(SeqTimer* t);
extern void func_0037D558(SeqNode* self);
extern void func_0037C720(SeqNode* self);
extern void func_003780F8(unsigned short angle, float* l, float* r);
extern int SdeSystemOutModeGet(void); /* sound output mode: 0 mono, 1 stereo, 2 surround */

/* The node's word at 0x48 (definition in 002b5e50.c). */
int func_00373A50(void* node);

extern SeqLink D_0076CEC0[3];

#endif /* GODHAND_SEQNODE_H */
