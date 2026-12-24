/* Included ahead of every file that scripts/decomp_functions.py writes. It
 * declares functions that the decompilation calls without a declaration, because
 * C then assumes that they return an int. */
#ifndef GAME_DECOMP_H
#define GAME_DECOMP_H

#include <stdint.h>

#include "libps2/cri.h"

#ifdef __cplusplus
extern "C" {
#endif

struct cDvd;
struct cDvdJob;

/* memset */
void* func_003A52F0(void* data, int value, unsigned int size);

/* The status of the running job's file, as func_003244C8 returns it. */
int func_002018D0(struct cDvd* self);

void cDvd_init(struct cDvd* self);
struct cDvdJob* cDvd_takeFreeJob(struct cDvd* self);
void cDvd_startJobHeap(struct cDvd* self, struct cDvdJob* job);
void cDvd_cancelAll(struct cDvd* self);
void func_002011B0(struct cDvd* self); /* step the queue until it's idle */
void func_00201250(struct cDvd* self);

#ifdef __cplusplus
}
#endif

#endif
