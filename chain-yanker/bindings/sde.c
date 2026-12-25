#include "bindings/sde.h"

#include <stddef.h>

#include "bindings/cri.h"

int StoreSoundEntry_3749D8(short a0, void* a1) {
    STAND_IN(StoreSoundEntry_3749D8, ARG(a0), ARG(a1));
    return -1;
}

int func_00374AE0(int id) {
    STAND_IN(func_00374AE0, ARG(id));
    return 0;
}

void func_00374B70(short bank, void* hdr, int sysMem, int size, void* ext) {
    STAND_IN(func_00374B70, ARG(bank), ARG(hdr), ARG(sysMem), ARG(size), ARG(ext));
}

int SdeIssTblGet(short a0, short a1, void* a2) {
    STAND_IN(SdeIssTblGet, ARG(a0), ARG(a1), ARG(a2));
    return -1;
}

int BuildSoundNode_374DF8(SndEntryParam* e, int id) {
    STAND_IN(BuildSoundNode_374DF8, ARG(e), ARG(id));
    return -1;
}

int AddSoundEntry_374F30(int id, SndEntryParam* e) {
    STAND_IN(AddSoundEntry_374F30, ARG(id), ARG(e));
    return -1;
}

int func_00375050(int arg0, short arg1) {
    STAND_IN(func_00375050, ARG(arg0), ARG(arg1));
    return 0;
}

int SdeIssStatusGetBySndId(int a0) {
    STAND_IN(SdeIssStatusGetBySndId, ARG(a0));
    return 0;
}

int func_00375128(short a0) {
    STAND_IN(func_00375128, ARG(a0));
    return 0;
}

int SdeIssEndCheck(void) {
    STAND_IN(SdeIssEndCheck);
    return 0;
}

int UpdateEntryVolume_3751B8(SndEntryParam* e, short dist) {
    STAND_IN(UpdateEntryVolume_3751B8, ARG(e), ARG(dist));
    return -1;
}

int UpdateEntryParams_3752A0(SndEntryParam* e, int pan) {
    STAND_IN(UpdateEntryParams_3752A0, ARG(e), ARG(pan));
    return -1;
}

void sndDrv_start(void) {
    STAND_IN(sndDrv_start);
}

void func_00375380(void) {
    STAND_IN(func_00375380);
}

void func_00375500(void) {
    STAND_IN(func_00375500);
}

void SdeSystemVolSet(SndSystemVol* vol) {
    STAND_IN(SdeSystemVolSet, ARG(vol));
}

/* 0 is mono, 1 stereo and 2 surround. */
static int sOutMode;

int SdeSystemOutModeGet(void) {
    return sOutMode;
}

void SdeSystemOutModeSet(int mode) {
    ADXT_SetOutputMono(mode == 0);
    sOutMode = mode;
}

void SdePlayVolReset(unsigned char f) {
    STAND_IN(SdePlayVolReset, ARG(f));
}

void SdeSsqHedOpen(short bank, void* hdr, int sysMem, int size) {
    STAND_IN(SdeSsqHedOpen, ARG(bank), ARG(hdr), ARG(sysMem), ARG(size));
}

void func_00375A78(short index) {
    STAND_IN(func_00375A78, ARG(index));
}

int SdeSndIdNew(void) {
    STAND_IN(SdeSndIdNew);
    return 0;
}
