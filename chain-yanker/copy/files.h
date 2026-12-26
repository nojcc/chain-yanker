/* Reads the player's copy of the game. Copy::OpenGame, in copy/copy.h,
 * has to open it first: until then there are no files. Any thread can call
 * these. */
#ifndef COPY_FILES_H
#define COPY_FILES_H

#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/* A file at the top of the disc, or in an archive there. It needs no closing. */
typedef struct GameFile {
    const void* container;
    uint64_t offset;
    uint64_t size;
} GameFile;

typedef struct GameArchive GameArchive;

/* Finds a file at the top of the disc. Case doesn't matter. Returns 0 if there is
 * none. */
int Copy_FindGameFile(const char* name, GameFile* file);

/* Copies size bytes, starting offset bytes into the file. Anything past the end
 * of the file is filled with zeros. Returns 0, after logging why, if it can't. */
int Copy_ReadGameFile(const GameFile* file, uint64_t offset, void* buffer, size_t size);

/* Returns size bytes of the game's program that are at an address when the PS2
 * runs it, or null if it doesn't have them all. They stay until Copy::CloseGame. */
const void* Copy_GetProgramData(uint32_t address, uint32_t size);

/* Copies those bytes instead. Returns 0, without a change, if the program doesn't have them all. */
int Copy_ReadProgramData(uint32_t address, void* to, uint32_t size);

/* Opens an AFS archive. Returns null, after logging why, if it isn't one. */
GameArchive* Copy_OpenArchive(const GameFile* file);
void Copy_CloseArchive(GameArchive* archive);

/* Finds a file in an archive by its number. Returns 0 if there is none. */
int Copy_FindArchiveFile(const GameArchive* archive, int index, GameFile* file);

/* Whether data is a texture that the game's code can load, with everything it needs. */
int Copy_IsTexture(const void* data, size_t size);

#ifdef __cplusplus
}
#endif

#endif
