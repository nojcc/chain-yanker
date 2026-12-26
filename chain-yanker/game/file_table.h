/* The game's list of the files in _DATA.AFS, loaded from GODHAND.FST. */
#ifndef GAME_FILE_TABLE_H
#define GAME_FILE_TABLE_H

/* An entry of the list, as it is in the file. The offsets in it become addresses once it's
 * loaded. The decompilation's func_001FFA68 has its own copy of this. */
typedef struct PathNode {
    unsigned char type;    /* 0x00 1 = folder, 2 = file, 3 = end of a folder, 0 = none */
    unsigned char size[3]; /* 0x01 a file's size, rounded up, in units of 16 bytes: the high byte, then the low 16
                            * bits */
    char* name;            /* 0x04 */
    union {
        struct PathNode* child; /* a folder's first node */
        int index;              /* a file's number in _DATA.AFS */
    } value;                    /* 0x08 */
} PathNode;                     /* 0x0C */

typedef struct PathTable {
    PathNode* root; /* 0x00 */
    char unk04[0x15];
    char alias[0x20]; /* 0x19 a name that matches every folder */
} PathTable;

extern PathTable D_00580D40;

/* Clears the table. */
int* InitSlotTable_1FF800(int* self);

/* Loads _DATA.AFS as partition 0, then the table. Returns 0 if it can't. */
int func_001FF858(PathTable* self);

/* Turns the offsets in the contents of GODHAND.FST into addresses, as the PS2 does. Returns
 * the first node, or NULL if one of them isn't inside the contents. */
PathNode* RelocateFileTable(void* data, unsigned int size);

/* Finds a file by its path, in any case, with / or \ between folders. */
PathNode* func_001FFA68(PathTable* self, const char* path);

/* Returns a file's number, or -1 if the table doesn't have it. Sets size, unless
 * it's null, to its size in the table, or to 0. */
int FindEntryValue_1FF9C0(PathTable* self, const char* path, int* size);

#endif
