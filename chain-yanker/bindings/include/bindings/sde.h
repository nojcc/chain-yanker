#ifndef BINDINGS_SDE_H
#define BINDINGS_SDE_H

#include "bindings/stand_in.h"
#include "godhand/SndEntry.h"
#include "godhand/cSnd.h"
#include "godhand/seqNode.h"
#include "godhand/sndBank.h"
#include "godhand/sndTiming.h"

PS2_BEGIN_DECLS

PS2_UNCONFIRMED int SdeIssTblGet(short a0, short a1, void* a2);
PS2_UNCONFIRMED int SdeIssEndCheck(void);
PS2_UNCONFIRMED void sndDrv_start(void);

PS2_END_DECLS

#endif
