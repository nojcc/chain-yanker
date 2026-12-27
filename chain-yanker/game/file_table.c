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

/* Load an archive, and read a file into a new buffer. Both wait until that's done. */
void LoadAndWaitReady_1FFBF0(char* self, int name);
void* AllocSlotEntry_1FFC60(int self, int name);

/* The size of a file at the top of the disc, or 0 if it isn't there. */
static unsigned int SizeOf(const char* name) {
    void* file = func_00323618(name, NULL);
    unsigned int size = 0;
    if (file != NULL) {
        size = (unsigned int)func_003243C8(file) << 11;
        ADXF_Close(file);
    }
    return size;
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
    size = SizeOf(D_0042C6C8);
    if (size == 0 || SizeOf(D_0042C6B8) == 0) {
        return 0;
    }
    LoadAndWaitReady_1FFBF0((char*)self, (int)D_0042C6B8);
    if (func_00323000(0) != 3) {
        return 0;
    }
    data = AllocSlotEntry_1FFC60((int)self, (int)D_0042C6C8);
    self->root = RelocateFileTable(data, size);
    if (self->root == NULL) {
        Ps2_LogError("The game's file list can't be used");
        return 0;
    }
    return 1;
}
