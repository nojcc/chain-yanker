#ifndef BINDINGS_SDE_H
#define BINDINGS_SDE_H

#include "bindings/stand_in.h"

PS2_BEGIN_DECLS

typedef struct SndEntryParam SndEntryParam;
typedef struct SndSystemVol SndSystemVol;

PS2_UNCONFIRMED int StoreSoundEntry_3749D8(short a0, void* a1);
int func_00374AE0(int id);
PS2_UNCONFIRMED void func_00374B70(short bank, void* hdr, int sysMem, int size, void* ext);
PS2_UNCONFIRMED int SdeIssTblGet(short a0, short a1, void* a2);
int BuildSoundNode_374DF8(SndEntryParam* e, int id);
int AddSoundEntry_374F30(int id, SndEntryParam* e);
PS2_UNCONFIRMED int func_00375050(int arg0, short arg1);
PS2_UNCONFIRMED int SdeIssStatusGetBySndId(int a0);
PS2_UNCONFIRMED int func_00375128(short a0);
PS2_UNCONFIRMED int SdeIssEndCheck(void);
int UpdateEntryVolume_3751B8(SndEntryParam* e, short dist);
int UpdateEntryParams_3752A0(SndEntryParam* e, int pan);
PS2_UNCONFIRMED void sndDrv_start(void);
void func_00375380(void);
void func_00375500(void);
void SdeSystemVolSet(SndSystemVol* vol);
int SdeSystemOutModeGet(void);
void SdeSystemOutModeSet(int mode);
void SdePlayVolReset(unsigned char f);
PS2_UNCONFIRMED void SdeSsqHedOpen(short bank, void* hdr, int sysMem, int size);
PS2_UNCONFIRMED void func_00375A78(short index);
PS2_UNCONFIRMED int SdeSndIdNew(void);

PS2_END_DECLS

#endif
