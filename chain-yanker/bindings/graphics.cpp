#include "bindings/graphics.h"

#include "bindings/system.h"
#include "chainyanker/time.h"

enum { CSR_FIELD = 1 << 13 };

volatile int Ps2_Timer0Count;

static volatile unsigned long long sCsr;
static int (*sVblankHandler)(void);

const volatile unsigned long long* Ps2_GsCsr(void) {
    return &sCsr;
}

void func_00395058(void) {
    STAND_IN(func_00395058);
}

int sceGsSyncPath(int mode, int timeout) {
    STAND_IN(sceGsSyncPath, ARG(mode), ARG(timeout));
    return 0;
}

int sceGsResetGraph(short mode, short inter, short omode, short ffmode) {
    STAND_IN(sceGsResetGraph, ARG(mode), ARG(inter), ARG(omode), ARG(ffmode));
    return 0;
}

/* Waits for the next vertical blank. On the PS2 the handler interrupts whatever
 * runs when one happens. Here it runs in this function, once for each vertical
 * blank since the last call. */
int sceGsSyncV(int mode) {
    for (int count = ChainYanker::WaitForVerticalBlank(); count > 0; count--) {
        sCsr = sCsr ^ CSR_FIELD;
        if (sVblankHandler != nullptr) {
            sVblankHandler();
        }
    }
    return (sCsr & CSR_FIELD) != 0;
}

int sceGsSetDefLoadImage(void* di, short dbp, short dbw, short dpsm, short dsax, short dsay, short rrw, short rrh) {
    STAND_IN(sceGsSetDefLoadImage, ARG(di), ARG(dbp), ARG(dbw), ARG(dpsm), ARG(dsax), ARG(dsay), ARG(rrw), ARG(rrh));
    return 0;
}

int sceGsSetDefStoreImage(void* sg, short sbp, short sbw, short spsm, short ssax, short ssay, short rrw, short rrh) {
    STAND_IN(sceGsSetDefStoreImage, ARG(sg), ARG(sbp), ARG(sbw), ARG(spsm), ARG(ssax), ARG(ssay), ARG(rrw), ARG(rrh));
    return 0;
}

int sceGsExecLoadImage(void* lp, void* srcaddr) {
    STAND_IN(sceGsExecLoadImage, ARG(lp), ARG(srcaddr));
    return 0;
}

int sceGsExecStoreImage(void* sp, void* dstaddr) {
    STAND_IN(sceGsExecStoreImage, ARG(sp), ARG(dstaddr));
    return 0;
}

void* sceGsSyncVCallback(void* handler) {
    void* previous = reinterpret_cast<void*>(sVblankHandler);
    sVblankHandler = reinterpret_cast<int (*)(void)>(handler);
    return previous;
}

unsigned long long func_00396008(unsigned long long newMask) {
    STAND_IN(func_00396008, ARG(newMask));
    return 0;
}

void sceGsSetHalfOffset(void* draw, short centerx, short centery, short halfoff) {
    STAND_IN(sceGsSetHalfOffset, ARG(draw), ARG(centerx), ARG(centery), ARG(halfoff));
}

void func_003960D0(void* a0, short a1, short a2, short a3) {
    STAND_IN(func_003960D0, ARG(a0), ARG(a1), ARG(a2), ARG(a3));
}

void func_00396158(void* db, short psm, short w, short h, short ztest, short zpsm, short clear) {
    STAND_IN(func_00396158, ARG(db), ARG(psm), ARG(w), ARG(h), ARG(ztest), ARG(zpsm), ARG(clear));
}

int sceGsSwapDBuff(void* db, int id) {
    STAND_IN(sceGsSwapDBuff, ARG(db), ARG(id));
    return 0;
}

unsigned long long Tramp_GsGetIMR_3964A0(void) {
    STAND_IN(Tramp_GsGetIMR_3964A0);
    return 0;
}

int func_00397128(int mode) {
    STAND_IN(func_00397128, ARG(mode));
    return 0;
}

void sceDmaSend(sceDmaChan* chan, void* tag) {
    STAND_IN(sceDmaSend, ARG(chan), ARG(tag));
}

int sceDmaSync(volatile sceDmaChan* chan, int mode, int timeout) {
    STAND_IN(sceDmaSync, ARG(chan), ARG(mode), ARG(timeout));
    return 0;
}
