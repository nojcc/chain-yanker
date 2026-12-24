/* The game's list of the files in _DATA.AFS, loaded from GODHAND.FST. */
#ifndef GAME_FILE_TABLE_H
#define GAME_FILE_TABLE_H

/* The decompilation's func_001FFA68 has its own copy of these two structs, which
 * must stay the same. On the PS2 a node is 12 bytes, as in the file. */
typedef struct PathNode {
    unsigned char type;    /* 1 = folder, 2 = file, 3 = end of a folder, 0 = none */
    unsigned char size[3]; /* a file's size, rounded up, in units of 16 bytes: the high byte, then the low 16 bits */
    char* name;
    union {
        struct PathNode* child; /* a folder's first node */
        int index;              /* a file's number in _DATA.AFS */
    } value;
} PathNode;

typedef struct PathTable {
    PathNode* root;
    char unk04[0x15];
    char alias[0x20]; /* a name that matches every folder */
} PathTable;

extern PathTable D_00580D40;

/* Clears the table. */
PathTable* InitSlotTable_1FF800(PathTable* self);

/* Loads _DATA.AFS as partition 0, then the table. Returns 0 if it can't. */
int func_001FF858(PathTable* self);

/* Converts the contents of GODHAND.FST to nodes in a new block of memory. Their
 * names stay in data. Returns NULL if the contents can't be used. */
PathNode* ConvertFileTable(unsigned char* data, unsigned int size);

/* Finds a file by its path, in any case, with / or \ between folders. */
PathNode* func_001FFA68(PathTable* self, const char* path);

/* Returns a file's number, or -1 if the table doesn't have it. Sets size, unless
 * it's null, to its size in the table, or to 0. key isn't used. */
int FindEntryValue_1FF9C0(char* table, const char* path, int* size, char* key);

#endif
