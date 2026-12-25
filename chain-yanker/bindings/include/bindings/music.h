/* CRI's player for music. The game reaches it through its sound layer, whose code declares
 * these functions itself. A handle is a number from 1. */
#ifndef BINDINGS_MUSIC_H
#define BINDINGS_MUSIC_H

#include "bindings/stand_in.h"
#include "copy/files.h"

PS2_BEGIN_DECLS

PS2_UNCONFIRMED int func_00329438(int a0, void* a1, int a2);
PS2_UNCONFIRMED int func_003297A8(void* a0, int a1);
PS2_UNCONFIRMED void ADXT_Destroy(int a0);
PS2_UNCONFIRMED void func_0032BB48(int a0, int a1, int a2);
PS2_UNCONFIRMED void ADXT_Stop(int a0);
PS2_UNCONFIRMED void func_0032B300(int a0, int a1);
PS2_UNCONFIRMED void func_0032B188(int a0, int a1);
PS2_UNCONFIRMED void ADXT_SetOutVol(int a0, int a1);
PS2_UNCONFIRMED void ADXT_SetReloadTime(int a0, int a1, int a2, float f);
PS2_UNCONFIRMED int GuardedCall_00329FD0_329F98(int a0);

/* Finds a file in a partition that func_00322A68 or func_00322AF8 loaded. Returns 0, after
 * logging it, if there is none. */
int Cri_FindPartitionFile(int partition, int index, GameFile* file);

PS2_END_DECLS

#endif
