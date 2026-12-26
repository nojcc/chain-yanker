#include "bindings/sif.h"

#include <stddef.h>
#include <string.h>

#include "bindings/sound_driver.h"
#include "ps2/translated.h"

/* The I/O processor's memory that programs can take, without what its system uses. Address 0
 * is never given out. The main processor has the memory at IOP_MEMORY. */
enum { IOP_START = 0x20000, IOP_SIZE = 0x200000, IOP_BLOCK_NUM = 128, IOP_MEMORY = 0x1C000000 };

/* The parts that are taken, in the order of their addresses. */
static struct IopBlock {
    unsigned int address, size;
} sIopBlocks[IOP_BLOCK_NUM];
static int sIopBlockCount;

unsigned int Iop_Allocate(unsigned int size) {
    unsigned int address = IOP_START;
    int i;
    if (size == 0 || size > IOP_SIZE - IOP_START || sIopBlockCount == IOP_BLOCK_NUM) {
        return 0;
    }
    size = (size + 0xFF) & ~0xFFu; /* the PS2 gives whole blocks of 256 bytes */
    for (i = 0; i < sIopBlockCount && sIopBlocks[i].address - address < size; i++) {
        address = sIopBlocks[i].address + sIopBlocks[i].size;
    }
    if (size > IOP_SIZE - address) {
        return 0;
    }
    memmove(&sIopBlocks[i + 1], &sIopBlocks[i], sizeof(sIopBlocks[0]) * (size_t)(sIopBlockCount - i));
    sIopBlocks[i].address = address;
    sIopBlocks[i].size = size;
    sIopBlockCount++;
    return address;
}

int Iop_Free(unsigned int address) {
    int i;
    for (i = 0; i < sIopBlockCount; i++) {
        if (sIopBlocks[i].address == address) {
            sIopBlockCount--;
            memmove(&sIopBlocks[i], &sIopBlocks[i + 1], sizeof(sIopBlocks[0]) * (size_t)(sIopBlockCount - i));
            return 0;
        }
    }
    return -1;
}

void* Iop_Memory(unsigned int address, unsigned int size) {
    if (address < IOP_START || address >= IOP_SIZE || size > IOP_SIZE - address) {
        return NULL;
    }
    return PTR(void*, IOP_MEMORY + address);
}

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

void* sceSifAllocIopHeap(int size) {
    const unsigned int address = size > 0 ? Iop_Allocate((unsigned int)size) : 0;
    return address != 0 ? PTR(void*, address) : NULL;
}

int Tramp_sceSifFreeSysMemory_3B5A50(void* a0) {
    return Iop_Free(ADDRESS(a0));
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
