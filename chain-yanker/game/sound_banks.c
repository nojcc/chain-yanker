/* Loads banks of sound effects: the parts that the port can't take from the decompilation.
 * docs/sound.md describes the files. */
#include <stddef.h>
#include <string.h>

#include "bindings/sound_driver.h"
#include "game/data.h"
#include "game/decomp.h"
#include "game/sound.h"
#include "godhand/gameWork.h"

enum { BANK_ROOM = 2 };

/* The room's part of the sound processor's memory, and the enemies' part of that. */
enum { ROOM_MEMORY = 0x100000, ROOM_MEMORY_SIZE = 0xFFFC0, ENEMY_MEMORY_SIZE = 0xC8000 };

/* The bank for a room that has none of its own */
enum { ANY_ROOM = 0x100 };

cSndMemHeap D_00602F80, D_00603310, D_006036A0;
char D_00603A40[1];

int func_003A6C58(char* to, const char* format, ...);
void cScenario_sleepFrames(int frames);

/* Takes memory from the start of a gap, and puts its block before the gap's, which is
 * the block after it. */
int cSndMemHeap_Alloc(cSndMemHeap* heap, int size) {
    cSndMemBlk* gap;
    cSndMemBlk* block;
    size = (size + 15) & ~15;
    gap = cSndMemHeap_FindFitBlk(heap, (unsigned int)size);
    if (gap == NULL || (block = cSndMemHeap_FindUnusedBlk(heap)) == NULL) {
        return 0;
    }
    block->owner = heap;
    block->next = gap;
    block->prev = gap->prev;
    block->size = size;
    block->freeSize = gap->freeSize - size;
    block->top = gap->top + size;
    block->base = gap->top;
    if (gap->prev != NULL) {
        gap->prev->next = block;
    }
    gap->freeSize = 0;
    gap->prev = block;
    return block->base;
}

int Forward2D2F78_2D3020(void* queue, int from, int to, int size) {
    const void* data = Ps2_Pointer((unsigned int)from);
    void* memory = Iop_Memory((unsigned int)to, (unsigned int)size);
    (void)queue;
    if (data == NULL || memory == NULL) {
        return 0;
    }
    memcpy(memory, data, (size_t)size);
    return 1;
}

int func_002D30E0(void* queue, int from, int to, int size) {
    const void* data = Ps2_Pointer((unsigned int)from);
    (void)queue;
    return data != NULL && SoundMemory_Write(to, data, size);
}

int BankTable_isKeyFree(void* queue, int id) {
    (void)queue;
    (void)id;
    return 1;
}

/* The name for a number. The first bank and some other kinds have none. */
void cSeData_MakeFileName(cSeData* d, int bankId, int number, char* name) {
    enum { ENEMY = 1, ROOM = 2, PLAYER = 3, BOSS = 6 };
    (void)d;
    name[0] = '\0';
    if (bankId == ROOM) {
        func_003A6C58(name, D_0044D018, D_003C3100[ROOM], number & 0xFFF);
    } else if (bankId == PLAYER || bankId == BOSS) {
        func_003A6C58(name, D_0044D010, D_003C3100[bankId], number & 0xFF);
    } else if (bankId == ENEMY || (bankId >= 7 && bankId <= 13) || (bankId >= 16 && bankId <= 19)) {
        func_003A6C58(name, D_0044D010, D_003C3100[ENEMY], number & 0xFF);
    }
}

/* Leaves out the room's own places for sounds, its reverb and its music, which are in the
 * room's data. */
void func_002CABE8(cSnd* self) {
    cSndMemHeap_OpenRoot(&D_00603310, ROOM_MEMORY, ROOM_MEMORY_SIZE);
    cSndMemHeap_OpenSub(&D_006036A0, &D_00603310, ENEMY_MEMORY_SIZE);
    if (cSnd_SeLoadNo(self, BANK_ROOM, D_007474A0.room) == 0) {
        cSnd_SeLoadNo(self, BANK_ROOM, ANY_ROOM);
    }
    while (!cSnd_SeIsLoaded(self, BANK_ROOM)) {
        cScenario_sleepFrames(1);
    }
}
