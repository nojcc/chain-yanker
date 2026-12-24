#ifndef BINDINGS_SIF_H
#define BINDINGS_SIF_H

#include "bindings/stand_in.h"

PS2_BEGIN_DECLS

PS2_UNCONFIRMED int func_003A11F8(void);
PS2_UNCONFIRMED int sceSdRemote(int arg, ...);
PS2_UNCONFIRMED int SifDmaStat(unsigned int id);
PS2_UNCONFIRMED int func_003B2148(void* a, int b);
void sceSifInitRpc(int mode);
PS2_UNCONFIRMED int sceSifInitIopHeap(void);
PS2_UNCONFIRMED void* sceSifAllocIopHeap(int size);
PS2_UNCONFIRMED int Tramp_sceSifFreeSysMemory_3B5A50(void* a0);
PS2_UNCONFIRMED int sceSifLoadFileReset(void);
PS2_UNCONFIRMED int func_003B5E50(void* a0, int a1, const void* a2);
PS2_UNCONFIRMED int sceSifLoadModule(const char* a0, int a1, const void* a2);
PS2_UNCONFIRMED int sceSifSyncIop(void);
PS2_UNCONFIRMED int sceSifRebootIop(const char* path);

PS2_END_DECLS

#endif
