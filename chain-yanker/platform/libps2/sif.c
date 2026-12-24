#include "libps2/sif.h"

#include <stddef.h>

int func_003A11F8(void) {
    STAND_IN(func_003A11F8);
    return 0;
}

int sceSdRemote(int arg, ...) {
    STAND_IN(sceSdRemote);
    return 0;
}

int SifDmaStat(unsigned int id) {
    STAND_IN(SifDmaStat);
    return -1;
}

int func_003B2148(void* a, int b) {
    STAND_IN(func_003B2148);
    return 1;
}

void sceSifInitRpc(int mode) {
    STAND_IN(sceSifInitRpc);
}

int sceSifInitIopHeap(void) {
    STAND_IN(sceSifInitIopHeap);
    return 0;
}

void* sceSifAllocIopHeap(int size) {
    STAND_IN(sceSifAllocIopHeap);
    return 0;
}

int Tramp_sceSifFreeSysMemory_3B5A50(void* a0) {
    STAND_IN(Tramp_sceSifFreeSysMemory_3B5A50);
    return 0;
}

int sceSifLoadFileReset(void) {
    STAND_IN(sceSifLoadFileReset);
    return 0;
}

int func_003B5E50(void* a0, int a1, const void* a2) {
    STAND_IN(func_003B5E50);
    return 1;
}

int sceSifLoadModule(const char* a0, int a1, const void* a2) {
    STAND_IN(sceSifLoadModule);
    return 1;
}

int sceSifSyncIop(void) {
    STAND_IN(sceSifSyncIop);
    return 1;
}

int sceSifRebootIop(const char* path) {
    STAND_IN(sceSifRebootIop);
    return 1;
}
