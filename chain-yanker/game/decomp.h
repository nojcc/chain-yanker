/* Included ahead of every file that scripts/decomp_functions.py writes. It
 * declares functions that the decompilation calls without a declaration, because
 * C then assumes that they return an int. */
#ifndef GAME_DECOMP_H
#define GAME_DECOMP_H

#include <stdint.h>

#include "game/game_work.h"
#include "bindings/cri.h"
#include "bindings/system.h"

#ifdef __cplusplus
extern "C" {
#endif

struct cDvd;
struct cDvdJob;
/* Gives back the last run of buffers that cIDManager_allocBufRun took. */
struct cIDManager;
int func_002ACF30(struct cIDManager* self, void* buf, int tag, int arg);
struct KeyRec;
struct cTaskWork;
struct PathNode;
struct PathTable;

/* A cTaskManager's fields that its header leaves unnamed. */
#define TASKMGR_COUNT(self) (*(unsigned short*)&(self)->unk0C[0])
#define TASKMGR_FIRST_ID(self) (*(unsigned short*)&(self)->unk0C[2])

/* The memory that packets for the graphics chip are made in, for the frames with an
 * even or an odd number. */
enum { PACKET_BUFFER_SIZE = 0x60000 };
char* Game_PacketBuffer(int odd);

/* The status of the running job's file, as func_003244C8 returns it. */
int func_002018D0(struct cDvd* self);

void cDvd_init(struct cDvd* self);
struct cDvdJob* cDvd_takeFreeJob(struct cDvd* self);
void cDvd_startJobHeap(struct cDvd* self, struct cDvdJob* job);
void cDvd_cancelAll(struct cDvd* self);
void func_002011B0(struct cDvd* self); /* step the queue until it's idle */
void func_00201250(struct cDvd* self);

/* game/movie.h explains it. */
struct cMovieTrack;
int func_002D3C78(struct cMovieTrack* track, const char** clip);

int KeyRec_findSegment(void* owner, short key, int n, struct KeyRec* rec);

#ifdef __cplusplus
}
#endif

#endif
