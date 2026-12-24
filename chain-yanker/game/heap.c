/* The game's heaps. The decompilation's allocator manages them. This file has
 * the parts that depend on the PS2's memory: where the heaps are, and code that
 * uses the block header by its size there. */
#include <stdlib.h>

#include "game/decomp.h"
#include "godhand/heapArena.h"

/* The game's structs hold pointers, so they take more space here. */
enum { MEMORY_SCALE = 2 };

cHeap D_00754200;
cHeap D_00754210;
cHeap D_00754220;
cHeap D_00754230;
cHeap D_00754240;
cHeap D_00754C10;
cHeap D_00754C20;
cHeap* D_003C3CF0;        /* the default heap */
unsigned char D_003C3CFC; /* 1 once the heaps are set up */

/* Flags of the game's state. Bit 0x80000 makes every allocation fail. */
unsigned int D_00747A34;

/* The heap keeps its memory when it's set up again. */
static void SetUp(cHeap* heap, void** memory, unsigned int size) {
    size *= MEMORY_SCALE;
    if (*memory == NULL) {
        *memory = calloc(1, size);
    }
    Arena_init(heap, *memory, size, 0);
}

/* Sets up every heap. The first is left alone if keep is 1. On the PS2 the first
 * four are at fixed addresses. */
void func_0030ECF8(int keep) {
    static void* memory[4];
    if (keep != 1) {
        SetUp(&D_00754200, &memory[0], 0x6B0000);
    }
    SetUp(&D_00754210, &memory[1], 0x1C0000);
    SetUp(&D_00754230, &memory[2], 0xB0000);
    SetUp(&D_00754220, &memory[3], 0xE3B000);
    Arena_init(&D_00754240, NULL, 0, 0);
    Arena_init(&D_00754C10, NULL, 0, 0);
    Arena_init(&D_00754C20, NULL, 0, 0);
    D_003C3CF0 = &D_00754220;
    D_003C3CFC = 1;
}

/* Shrinks a block to size bytes and gives the rest back. Returns NULL if the
 * block is smaller than that. */
char* func_002A9648(void* heap, char* data, unsigned int size) {
    cHeapBlk* block = (cHeapBlk*)data - 1;
    const unsigned int used = size + (unsigned int)sizeof(cHeapBlk);
    (void)heap;
    if (block->usedSize < used) {
        return NULL;
    }
    block->freeSize += block->usedSize - used;
    block->usedSize = used;
    return data;
}
