#ifndef BINDINGS_GRAPHICS_H
#define BINDINGS_GRAPHICS_H

#include "bindings/stand_in.h"

PS2_BEGIN_DECLS

typedef struct sceDmaChan sceDmaChan;

PS2_UNCONFIRMED void func_00395058(void);
int sceGsSyncPath(int mode, int timeout);
PS2_UNCONFIRMED int sceGsResetGraph(short mode, short inter, short omode, short ffmode);
PS2_UNCONFIRMED int sceGsSyncV(int mode);
PS2_UNCONFIRMED int sceGsExecLoadImage(void* lp, void* srcaddr);
PS2_UNCONFIRMED int sceGsExecStoreImage(void* sp, void* dstaddr);
PS2_UNCONFIRMED void* sceGsSyncVCallback(void* handler);
PS2_UNCONFIRMED unsigned long long func_00396008(unsigned long long newMask);
PS2_UNCONFIRMED void sceGsSetHalfOffset(void* draw, short centerx, short centery, short halfoff);
PS2_UNCONFIRMED void func_003960D0(void* a0, short a1, short a2, short a3);
PS2_UNCONFIRMED unsigned long long Tramp_GsGetIMR_3964A0(void);
PS2_UNCONFIRMED int func_00397128(int mode);
void sceDmaSend(sceDmaChan* chan, void* tag);
int sceDmaSync(volatile sceDmaChan* chan, int mode, int timeout);

/* Only the library's own functions call these. */
PS2_UNCONFIRMED void sceGsSetDefDispEnv(unsigned long long* env, short psm, short w, short h, short dx, short dy);
PS2_UNCONFIRMED void* GetD003F8560_395388(void);
PS2_UNCONFIRMED void sceGsPutDispEnv(const unsigned long long* env);
PS2_UNCONFIRMED int sceGsPutDrawEnv(const unsigned long long* packet);

PS2_END_DECLS

#endif
