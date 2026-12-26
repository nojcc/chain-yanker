/* Loads the game's list of files. The decompilation has no C for this part. */
#include "game/file_table.h"

#include "bindings/cri.h"
#include "bindings/graphics.h"
#include "bindings/system.h"
#include "game/data.h"
#include "godhand/heapArena.h"
#include "ps2/libc.h"

enum { NODE_FOLDER = 1 };

/* How the file starts. After this come the names, and then the nodes. */
typedef struct FileList {
    char unk00[8];
    unsigned int names; /* 0x08 where the names are */
    unsigned int nodes; /* 0x0C */
} FileList;

/* The memory that the game gives CRI's library for the partition's own table. */
extern char D_00580D80[0x3000];

/* Loads an archive at the top of the disc as partition 0, and waits for it. */
static int LoadAndWaitReady(const char* name) {
    if (func_00322AF8(0, name, NULL, D_00580D80) != 0) {
        return 0;
    }
    while (func_00323000(0) != 3) {
        sceGsSyncV(0);
    }
    return 1;
}

/* Reads a file at the top of the disc into a new buffer, and waits for it. */
static void* ReadWholeFile(const char* name, unsigned int* size) {
    void* data;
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

PathNode* RelocateFileTable(void* data, unsigned int size) {
    const FileList* list = data;
    char* start = data;
    PathNode* nodes;
    unsigned int count;
    unsigned int i;
    if (size < sizeof(*list) || list->names > list->nodes || list->nodes > size || list->nodes % 4 != 0) {
        return NULL;
    }
    nodes = (PathNode*)(start + list->nodes);
    count = (size - list->nodes) / (unsigned int)sizeof(*nodes);
    for (i = 0; i < count; i++) {
        PathNode* node = &nodes[i];
        const unsigned int name = (unsigned int)node->name;
        const unsigned int child = (unsigned int)node->value.index;
        if (name >= list->nodes - list->names) {
            return NULL;
        }
        node->name = start + list->names + name;
        if (node->type == NODE_FOLDER) {
            if (child % sizeof(*nodes) != 0 || child / sizeof(*nodes) >= count) {
                return NULL;
            }
            node->value.child = &nodes[child / sizeof(*nodes)];
        }
    }
    return nodes;
}

int func_001FF858(PathTable* self) {
    void* data;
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
    self->root = RelocateFileTable(data, size);
    if (self->root == NULL) {
        Ps2_LogError("The game's file list can't be used");
        return 0;
    }
    return 1;
}
