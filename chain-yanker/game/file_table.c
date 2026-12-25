#include "game/file_table.h"

#include <ctype.h>
#include <string.h>

#include <SDL3/SDL_log.h>

#include "game/data.h"
#include "game/decomp.h"
#include "godhand/heapArena.h"
#include "bindings/graphics.h"

/* A node as it is in the file. Its name and value are offsets there, and the PS2
 * adds an address to them in place. An address doesn't fit here, so the nodes
 * are converted. */
enum { FILE_NODE_SIZE = 12, FILE_NODE_NAME = 4, FILE_NODE_VALUE = 8 };

PathTable D_00580D40;

/* The memory that the game gives CRI's library for the partition's own table. */
static char sPartitionInfo[0x3000];

int BuildPackedAddr_1FFD98(int unused, unsigned char* node);

PathTable* InitSlotTable_1FF800(PathTable* self) {
    memset(self, 0, sizeof(*self));
    return self;
}

/* Loads an archive at the top of the disc as partition 0, and waits for it. */
static int LoadAndWaitReady(const char* name) {
    if (func_00322AF8(0, name, NULL, sPartitionInfo) != 0) {
        return 0;
    }
    while (func_00323000(0) != 3) {
        sceGsSyncV(0);
    }
    return 1;
}

/* Reads a file at the top of the disc into a new buffer, and waits for it. */
static unsigned char* ReadWholeFile(const char* name, unsigned int* size) {
    unsigned char* data;
    int sectors;
    void* file = func_00323618(name, NULL);
    if (file == NULL) {
        return NULL;
    }
    sectors = func_003243C8(file);
    *size = (unsigned int)sectors << 11;
    data = _MemoryAlloc(*size, 0x40, &D_00754200);
    if (data != NULL) {
        func_00323E80(file, sectors, data);
        while (func_003244C8(file) != 3) {
            sceGsSyncV(0);
        }
    }
    ADXF_Close(file);
    return data;
}

static unsigned int Read32(const unsigned char* data) {
    return data[0] | (unsigned int)data[1] << 8 | (unsigned int)data[2] << 16 | (unsigned int)data[3] << 24;
}

PathNode* ConvertFileTable(unsigned char* data, unsigned int size) {
    const unsigned int names = size >= 16 ? Read32(&data[8]) : 1;
    const unsigned int first = size >= 16 ? Read32(&data[12]) : 0;
    unsigned int count;
    unsigned int i;
    PathNode* nodes;
    if (names > first || first > size) {
        return NULL;
    }
    count = (size - first) / FILE_NODE_SIZE;
    nodes = _MemoryAlloc(count * (unsigned int)sizeof(PathNode), 0x10, &D_00754200);
    if (nodes == NULL) {
        return NULL;
    }
    for (i = 0; i < count; i++) {
        const unsigned char* from = &data[first + i * FILE_NODE_SIZE];
        const unsigned int name = Read32(&from[FILE_NODE_NAME]);
        const unsigned int value = Read32(&from[FILE_NODE_VALUE]);
        PathNode* to = &nodes[i];
        memset(to, 0, sizeof(*to));
        to->type = from[0];
        memcpy(to->size, &from[1], sizeof(to->size));
        if (name >= first - names) {
            break;
        }
        to->name = (char*)&data[names + name];
        if (to->type != 1) {
            to->value.index = (int)value;
        } else if (value % FILE_NODE_SIZE == 0 && value / FILE_NODE_SIZE < count) {
            to->value.child = &nodes[value / FILE_NODE_SIZE];
        } else {
            break;
        }
    }
    if (i < count) {
        cHeap_free(&D_00754200, nodes);
        return NULL;
    }
    return nodes;
}

int func_001FF858(PathTable* self) {
    unsigned char* data;
    unsigned int size;
    size_t i;
    self->root = NULL;
    memset(self->alias, 0, sizeof(self->alias));
    /* Names are looked up in lower case. */
    for (i = 0; i < sizeof(self->alias) - 1 && D_0042C6B0[i] != '\0'; i++) {
        self->alias[i] = (char)tolower((unsigned char)D_0042C6B0[i]);
    }
    if (!LoadAndWaitReady(D_0042C6B8)) {
        return 0;
    }
    data = ReadWholeFile(D_0042C6C8, &size);
    if (data == NULL) {
        return 0;
    }
    self->root = ConvertFileTable(data, size);
    if (self->root == NULL) {
        SDL_LogError(SDL_LOG_CATEGORY_APPLICATION, "The game's file list can't be used");
        return 0;
    }
    return 1;
}

int FindEntryValue_1FF9C0(char* table, const char* path, int* size, char* key) {
    PathNode* node = func_001FFA68((PathTable*)table, path);
    (void)key;
    if (size != NULL) {
        *size = node != NULL ? BuildPackedAddr_1FFD98(0, &node->type) : 0;
    }
    return node != NULL ? node->value.index : -1;
}
