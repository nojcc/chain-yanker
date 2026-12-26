/* The game's heaps. The decompilation's allocator manages them, and this says where they are. */
#include <stddef.h>

#include "godhand/heapArena.h"

/* They have twice as much room as on the PS2, so that larger files can be loaded whole. That's
 * more memory than the PS2 has, so they start where its memory ends. Ps2_Start makes enough. */
enum { HEAPS = 0x02000000, HEAP_SCALE = 2 };

/* Their sizes on the PS2 */
enum { FIRST_SIZE = 0x6B0000, SECOND_SIZE = 0x1C0000, THIRD_SIZE = 0xB0000, DEFAULT_SIZE = 0xE3B000 };

extern char D_003C3CFC; /* 1 once the heaps are set up */

/* Returns where the next one starts. */
static unsigned int SetUp(cHeap* heap, unsigned int start, unsigned int size) {
    size *= HEAP_SCALE;
    Arena_init(heap, (void*)start, size, 0);
    return start + size;
}

/* Sets up every heap. The first is left alone if keep is 1. */
void func_0030ECF8(int keep) {
    unsigned int start = HEAPS + FIRST_SIZE * HEAP_SCALE;
    if (keep != 1) {
        SetUp(&D_00754200, HEAPS, FIRST_SIZE);
    }
    start = SetUp(&D_00754210, start, SECOND_SIZE);
    start = SetUp(&D_00754230, start, THIRD_SIZE);
    SetUp(&D_00754220, start, DEFAULT_SIZE);
    Arena_init(&D_00754240, NULL, 0, 0);
    Arena_init(&D_00754C10, NULL, 0, 0);
    Arena_init(&D_00754C20, NULL, 0, 0);
    D_003C3CF0 = &D_00754220;
    D_003C3CFC = 1;
}
