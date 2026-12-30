#ifndef BINDINGS_GRAPHICS_H
#define BINDINGS_GRAPHICS_H

#include "bindings/stand_in.h"

PS2_BEGIN_DECLS

typedef struct sceDmaChan sceDmaChan;
typedef struct sceGsDrawEnv1 sceGsDrawEnv1;
typedef struct sceGsDrawEnv2 sceGsDrawEnv2;
typedef struct sceGsStoreImage sceGsStoreImage;

PS2_UNCONFIRMED void sceGsResetPath(void);
int sceGsSyncPath(int mode, int timeout);
PS2_UNCONFIRMED int sceGsResetGraph(short mode, short inter, short omode, short ffmode);
PS2_UNCONFIRMED int sceGsSyncV(int mode);
PS2_UNCONFIRMED void* sceGsSyncVCallback(void* handler);
PS2_UNCONFIRMED int sceGsSetDefLoadImage(void* di, short dbp, short dbw, short dpsm, short dsax, short dsay, short rrw,
                                         short rrh);
int sceGsSetDefStoreImage(sceGsStoreImage* sg, short sbp, short sbw, short spsm, short ssax, short ssay, short rrw,
                          short rrh);
PS2_UNCONFIRMED int sceGsExecLoadImage(void* lp, void* srcaddr);
int sceGsExecStoreImage(sceGsStoreImage* sp, void* dstaddr);
unsigned long long func_00396008(unsigned long long newMask);
PS2_UNCONFIRMED void func_00396158(void* db, short psm, short w, short h, short ztest, short zpsm, short clear);
PS2_UNCONFIRMED int sceGsSwapDBuff(void* db, int id);
void sceGsSetHalfOffset(sceGsDrawEnv1* draw, short centerx, short centery, short halfoff);
void func_003960D0(sceGsDrawEnv2* draw, short centerx, short centery, short halfoff);
unsigned long long Tramp_GsGetIMR_3964A0(void);
PS2_UNCONFIRMED int sceDmaReset(int mode);
void sceDmaSend(sceDmaChan* chan, void* tag);
int sceDmaSync(volatile sceDmaChan* chan, int mode, int timeout);

PS2_END_DECLS

#endif
