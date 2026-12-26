/* The graphics library's functions that make packets, and the one that sends them. They're the
 * decompilation's. */
#ifndef BINDINGS_GRAPHICS_PACKETS_H
#define BINDINGS_GRAPHICS_PACKETS_H

#include "bindings/stand_in.h"

PS2_BEGIN_DECLS

PS2_UNCONFIRMED int sceGsSetDefLoadImage(void* di, short dbp, short dbw, short dpsm, short dsax, short dsay, short rrw,
                                         short rrh);
PS2_UNCONFIRMED int sceGsSetDefStoreImage(void* sg, short sbp, short sbw, short spsm, short ssax, short ssay, short rrw,
                                          short rrh);
PS2_UNCONFIRMED void func_00396158(void* db, short psm, short w, short h, short ztest, short zpsm, short clear);
PS2_UNCONFIRMED int sceGsSwapDBuff(void* db, int id);

PS2_END_DECLS

#endif
