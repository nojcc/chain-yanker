/* The game's list of the files in _DATA.AFS, loaded from GODHAND.FST. */
#ifndef GAME_FILE_TABLE_H
#define GAME_FILE_TABLE_H

#include "godhand/pathTable.h"

extern PathTable D_00580D40;

/* Clears the table. */
int* InitSlotTable_1FF800(int* self);

/* Finds a file by its path, in any case, with / or \ between folders. */
PathNode* func_001FFA68(PathTable* self, const char* path);

/* Returns a file's number, or -1 if the table doesn't have it. Sets size, unless
 * it's null, to its size in the table, or to 0. */
int FindEntryValue_1FF9C0(PathTable* self, const char* path, int* size);

#endif
