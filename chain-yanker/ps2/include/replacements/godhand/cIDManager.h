/* Replaces the decompilation's godhand/cIDManager.h. The manager's table and jobs hold
 * pointers, and its pool holds entries that do, so they need more room than on the PS2. */
#ifndef GODHAND_CIDMANAGER_H
#define GODHAND_CIDMANAGER_H

#define CIDMGR_POOL_MAX 0x280 /* buffers in the pool */
/* Bytes per buffer: each is a cIDBaseEnt, which has 8 pointers. godhand/cIDBase.h isn't
 * included, because some files that use this one declare its functions differently. */
#define CIDMGR_BUF_SIZE ((int)((0xAC + 8 * (sizeof(void*) - 4) + sizeof(void*) - 1) / sizeof(void*) * sizeof(void*)))
#define CIDMGR_JOB_MAX 100

/* A resource: its layouts and its textures. */
typedef struct cIDPair {
    void* data;
    void* tex;
} cIDPair;

/* A run of buffers that a display took from the pool. */
typedef struct cIDJob {
    int tag; /* the resource's slot */
    int arg;
    void* buf;
    signed char bufNum;
    unsigned char active;
    char pad0E[2];
} cIDJob;

typedef struct cIDManager {
    cIDPair pair[0x20];
    cIDJob job[CIDMGR_JOB_MAX];
    int jobNum;
    _Alignas(8) char pool[CIDMGR_POOL_MAX * CIDMGR_BUF_SIZE];
    int poolUsed;
} cIDManager;

extern char D_0044AF70[]; /* what both parts are called in a resource file */
extern void* SearchData(void* name, void* table, int which);

/* The manager that displays use: D_003C2384 points at the word that holds it. The
 * system's own one is D_003C2388. */
extern cIDManager** D_003C2384;
extern cIDManager* D_003C2388;

void cIDManager_systemInit(cIDManager* self, unsigned int* data);
void cIDManager_setIDData(cIDManager* self, int slot, unsigned int* name);
int cIDManager_getLocalFileName(cIDManager* self, char* out, char* name, signed char lang);

/* The layout or texture with this number in a resource, counted from 1. */
void* func_002ACD78(cIDManager* self, int slot, unsigned int n);
void* cIDManager_getTexAddr(cIDManager* self, int slot, unsigned int idx);
void* cIDManager_getTexAddr_2ACE28(cIDManager* self, unsigned int idx); /* in the system's file */

/* Takes a run of n buffers from the pool. Returns 0 if there aren't that many. */
void* cIDManager_allocBufRun(cIDManager* self, int n, int tag, int arg);

#endif
