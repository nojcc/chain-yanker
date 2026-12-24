/* Loads files with the game's own code. */
#ifndef GAME_FILES_H
#define GAME_FILES_H

#ifdef __cplusplus
extern "C" {
#endif

/* Sets up the game's heaps, its list of files and its read queue, as the game
 * does when it starts. Platform::OpenGame has to open the game first. Returns 0,
 * after logging why, if it can't. */
int Game_StartFiles(void);

/* Steps the read queue, which the game does once per frame. */
void Game_UpdateFiles(void);

/* Queues a file, by its path in the game's list, to be read into a new buffer.
 * Returns the job's id, or 0 if there is no such file or it doesn't fit in
 * memory. Sets data to the buffer, which the queue fills later, and size to the
 * size in the game's list, which is often rounded up to 64 bytes. */
int Game_LoadFile(const char* path, void** data, int* size);

/* Whether a job is still queued or running. */
int Game_IsLoading(int id);

void Game_FreeFile(void* data);

#ifdef __cplusplus
}
#endif

#endif
