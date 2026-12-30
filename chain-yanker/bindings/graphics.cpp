// The PS2's graphics library. The game's own code draws through bindings/drawing.h instead, so nothing here makes or
// sends packets for the graphics chip.
#include "bindings/graphics.h"

#include "bindings/system.h"
#include "ps2host/memory.h"
#include "ps2host/time.h"

using Ps2Host::AddressOf;
using Ps2Host::PointerTo;

// The signal for PAL televisions, which sceGsResetGraph can choose.
enum { OUTPUT_PAL = 3 };

static unsigned int sVblankCount;
static unsigned int sVblankHandler; // its address

unsigned int Ps2_VblankCount(void) {
    return sVblankCount;
}

void sceGsResetPath(void) {
    STAND_IN(sceGsResetPath);
}

int sceGsSyncPath(int mode, int timeout) {
    STAND_IN(sceGsSyncPath, ARG(mode), ARG(timeout));
    return 0;
}

int sceGsResetGraph(short mode, short inter, short omode, short ffmode) {
    // Mode 1 only empties the chip's queue.
    if (mode == 0 || mode == 5) {
        Ps2Host::SetVideoMode(omode == OUTPUT_PAL ? Ps2Host::kPal : Ps2Host::kNtsc);
    }
    return 0;
}

/* Waits for the next vertical blank, and returns which field of the picture it is. On the
 * PS2 the handler interrupts whatever runs when one happens. Here it runs in this function,
 * once for each vertical blank since the last call. */
int sceGsSyncV(int mode) {
    for (int count = Ps2Host::WaitForVerticalBlank(); count > 0; count--) {
        sVblankCount++;
        if (sVblankHandler != 0) {
            reinterpret_cast<int (*)(void)>(Ps2Host_GetFunction(sVblankHandler))();
        }
    }
    return static_cast<int>(sVblankCount & 1);
}

void* sceGsSyncVCallback(void* handler) {
    void* previous = PointerTo(sVblankHandler);
    sVblankHandler = AddressOf(handler);
    return previous;
}

int sceGsSetDefLoadImage(void* di, short dbp, short dbw, short dpsm, short dsax, short dsay, short rrw, short rrh) {
    STAND_IN(sceGsSetDefLoadImage, ARG(di), ARG(dbp), ARG(dbw), ARG(dpsm), ARG(dsax), ARG(dsay), ARG(rrw), ARG(rrh));
    return 0;
}

int sceGsSetDefStoreImage(sceGsStoreImage* sg, short sbp, short sbw, short spsm, short ssax, short ssay, short rrw,
                          short rrh) {
    STAND_IN(sceGsSetDefStoreImage, ARG(sg), ARG(sbp), ARG(sbw), ARG(spsm), ARG(ssax), ARG(ssay), ARG(rrw), ARG(rrh));
    return 0;
}

int sceGsExecLoadImage(void* lp, void* srcaddr) {
    STAND_IN(sceGsExecLoadImage, ARG(lp), ARG(srcaddr));
    return 0;
}

int sceGsExecStoreImage(sceGsStoreImage* sp, void* dstaddr) {
    STAND_IN(sceGsExecStoreImage, ARG(sp), ARG(dstaddr));
    return 0;
}

unsigned long long func_00396008(unsigned long long newMask) {
    STAND_IN(func_00396008, ARG(newMask));
    return 0;
}

void func_00396158(void* db, short psm, short w, short h, short ztest, short zpsm, short clear) {
    STAND_IN(func_00396158, ARG(db), ARG(psm), ARG(w), ARG(h), ARG(ztest), ARG(zpsm), ARG(clear));
}

int sceGsSwapDBuff(void* db, int id) {
    STAND_IN(sceGsSwapDBuff, ARG(db), ARG(id));
    return 0;
}

void sceGsSetHalfOffset(sceGsDrawEnv1* draw, short centerx, short centery, short halfoff) {
    STAND_IN(sceGsSetHalfOffset, ARG(draw), ARG(centerx), ARG(centery), ARG(halfoff));
}

void func_003960D0(sceGsDrawEnv2* draw, short centerx, short centery, short halfoff) {
    STAND_IN(func_003960D0, ARG(draw), ARG(centerx), ARG(centery), ARG(halfoff));
}

unsigned long long Tramp_GsGetIMR_3964A0(void) {
    STAND_IN(Tramp_GsGetIMR_3964A0);
    return 0;
}

int sceDmaReset(int mode) {
    STAND_IN(sceDmaReset, ARG(mode));
    return 0;
}

void sceDmaSend(sceDmaChan* chan, void* tag) {
    STAND_IN(sceDmaSend, ARG(chan), ARG(tag));
}

int sceDmaSync(volatile sceDmaChan* chan, int mode, int timeout) {
    STAND_IN(sceDmaSync, ARG(chan), ARG(mode), ARG(timeout));
    return 0;
}
