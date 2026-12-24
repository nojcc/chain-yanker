#include "game/files.h"

#include <stddef.h>

#include "game/data.h"
#include "game/decomp.h"
#include "game/file_table.h"
#include "godhand/cDvd.h"
#include "godhand/heapArena.h"

void func_0030ECF8(int keep);

int Game_StartFiles(void) {
    if (!Game_LoadData()) {
        return 0;
    }
    func_0030ECF8(0);
    InitSlotTable_1FF800(&D_00580D40);
    cDvd_init(&D_00583F20);
    return func_001FF858(&D_00580D40);
}

void Game_UpdateFiles(void) {
    cDvd_step(&D_00583F20);
}

int Game_LoadFile(const char* path, void** data, int* size) {
    FindEntryValue_1FF9C0((char*)&D_00580D40, path, size, NULL);
    return cDvd_ReadAlloc(&D_00583F20, path, data, D_003C3CF0, 0, 0, 0, 0);
}

int Game_IsLoading(int id) {
    return cDvd_Check(&D_00583F20, id) != 0;
}

void Game_FreeFile(void* data) {
    cHeap_free(cHeap_ownerOf(data), data);
}
