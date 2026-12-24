/* Reads the player's copy of the game. Platform::OpenGame, in platform/game.h,
 * has to open it first: until then there are no files. Any thread can call
 * these. */
#ifndef PLATFORM_FILES_H
#define PLATFORM_FILES_H

#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/* A file in the game's folder, or in an archive there. It needs no closing. */
typedef struct GameFile {
    const void* container;
    uint64_t offset;
    uint64_t size;
} GameFile;

typedef struct GameArchive GameArchive;

/* Finds a file in the game's folder. Case doesn't matter. Returns 0 if there is
 * none. */
int Platform_FindGameFile(const char* name, GameFile* file);

/* Copies size bytes, starting offset bytes into the file. Anything past the end
 * of the file is filled with zeros. Returns 0, after logging why, if it can't. */
int Platform_ReadGameFile(const GameFile* file, uint64_t offset, void* buffer, size_t size);

/* Opens an AFS archive. Returns null, after logging why, if it isn't one. */
GameArchive* Platform_OpenArchive(const GameFile* file);
void Platform_CloseArchive(GameArchive* archive);

/* Finds a file in an archive by its number. Returns 0 if there is none. */
int Platform_FindArchiveFile(const GameArchive* archive, int index, GameFile* file);

#ifdef __cplusplus
}
#endif

#endif
