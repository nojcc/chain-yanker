#include "libps2/graphics.h"

#include <stddef.h>

void func_00395058(void) {
    STAND_IN(func_00395058);
}

int sceGsSyncPath(int mode, int timeout) {
    STAND_IN(sceGsSyncPath);
    return 0;
}

int sceGsResetGraph(short mode, short inter, short omode, short ffmode) {
    STAND_IN(sceGsResetGraph);
    return 0;
}

int sceGsSyncV(int mode) {
    STAND_IN(sceGsSyncV);
    return 0;
}

int sceGsSetDefLoadImage(void* di, short dbp, short dbw, short dpsm, short dsax, short dsay, short rrw, short rrh) {
    STAND_IN(sceGsSetDefLoadImage);
    return 0;
}

int sceGsSetDefStoreImage(void* sg, short sbp, short sbw, short spsm, short ssax, short ssay, short rrw, short rrh) {
    STAND_IN(sceGsSetDefStoreImage);
    return 0;
}

int sceGsExecLoadImage(void* lp, void* srcaddr) {
    STAND_IN(sceGsExecLoadImage);
    return 0;
}

int sceGsExecStoreImage(void* sp, void* dstaddr) {
    STAND_IN(sceGsExecStoreImage);
    return 0;
}

void* sceGsSyncVCallback(void* handler) {
    STAND_IN(sceGsSyncVCallback);
    return 0;
}

unsigned long long func_00396008(unsigned long long newMask) {
    STAND_IN(func_00396008);
    return 0;
}

void sceGsSetHalfOffset(void* draw, short centerx, short centery, short halfoff) {
    STAND_IN(sceGsSetHalfOffset);
}

void func_003960D0(void* a0, short a1, short a2, short a3) {
    STAND_IN(func_003960D0);
}

void func_00396158(void* db, short psm, short w, short h, short ztest, short zpsm, short clear) {
    STAND_IN(func_00396158);
}

int sceGsSwapDBuff(void* db, int id) {
    STAND_IN(sceGsSwapDBuff);
    return 0;
}

unsigned long long Tramp_GsGetIMR_3964A0(void) {
    STAND_IN(Tramp_GsGetIMR_3964A0);
    return 0;
}

int func_00397128(int mode) {
    STAND_IN(func_00397128);
    return 0;
}

void sceDmaSend(sceDmaChan* chan, void* tag) {
    STAND_IN(sceDmaSend);
}

int sceDmaSync(volatile sceDmaChan* chan, int mode, int timeout) {
    STAND_IN(sceDmaSync);
    return 0;
}
