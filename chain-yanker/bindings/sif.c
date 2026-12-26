#include "bindings/sif.h"

#include <stddef.h>

#include "bindings/sound_driver.h"
#include "ps2/translated.h"

int func_003A11F8(void) {
    STAND_IN(func_003A11F8);
    return 0;
}

int sceSdRemote(int arg, ...) {
    STAND_IN(sceSdRemote, ARG(arg));
    return 0;
}

int SifDmaStat(unsigned int id) {
    STAND_IN(SifDmaStat, ARG(id));
    return -1;
}

int func_003B2148(void* a, int b) {
    STAND_IN(func_003B2148, ARG(a), ARG(b));
    return 1;
}

void sceSifInitRpc(int mode) {
    STAND_IN(sceSifInitRpc, ARG(mode));
}

int sceSifInitIopHeap(void) {
    return 0;
}

/* The game asks for this memory to copy a bank's table of samples there, which the sound driver
 * takes instead. It never uses the memory itself, so what it gets isn't an address but the table's
 * number. */
void* sceSifAllocIopHeap(int size) {
    const int table = SoundDriver_OpenTable(size);
    return table != 0 ? PTR(void*, table) : NULL;
}

int Tramp_sceSifFreeSysMemory_3B5A50(void* a0) {
    return SoundDriver_CloseTable((int)ADDRESS(a0));
}

int sceSifLoadFileReset(void) {
    STAND_IN(sceSifLoadFileReset);
    return 0;
}

int func_003B5E50(void* a0, int a1, const void* a2) {
    STAND_IN(func_003B5E50, ARG(a0), ARG(a1), ARG(a2));
    return 1;
}

int sceSifLoadModule(const char* a0, int a1, const void* a2) {
    STAND_IN(sceSifLoadModule, ARG(a0), ARG(a1), ARG(a2));
    return 1;
}

int sceSifSyncIop(void) {
    STAND_IN(sceSifSyncIop);
    return 1;
}

int sceSifRebootIop(const char* path) {
    STAND_IN(sceSifRebootIop, ARG(path));
    return 1;
}
