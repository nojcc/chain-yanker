/* cDvd, the queue that reads the game's files. Takes the place of the
 * decompilation's header of the same name.
 *
 * Differences from the original, with the evidence in docs/pointers.csv:
 *
 * - cDvdJob.align is a pointer. Every caller stores the heap in it that the
 *   buffer came from.
 * - cDvd_ReadToBuffer takes its buffer as a pointer.
 *
 * The offsets in the comments are the PS2's. */
#ifndef PS2_REPLACEMENTS_CDVD_H
#define PS2_REPLACEMENTS_CDVD_H

#define CDVD_JOB_NUM 32

#ifdef __cplusplus
extern "C" {
#endif

struct cHeap;

typedef struct cDvdJob {
    int state;        /* 0x00 0 = free, 1 = queued */
    int id;           /* 0x04 handed back to the caller */
    int fileNo;       /* 0x08 the file's number in _DATA.AFS */
    char unk0C[0x60]; /* 0x0C file lookup key */
    int arg6C;        /* 0x6C jobs with a higher value are read first */
    int arg70;        /* 0x70 sector to start at */
    int blockNum;     /* 0x74 size in 0x800-byte blocks */
    int size;         /* 0x78 size in bytes */
    void* align;      /* 0x7C the heap that buf came from, 0 if none */
    void* buf;        /* 0x80 where the data lands */
    void* heap;       /* 0x84 the open file, 0 if none */
} cDvdJob;            /* 0x88 */

typedef struct cDvd {
    cDvdJob* cur;              /* 0x000 job being read, 0 = idle */
    cDvdJob job[CDVD_JOB_NUM]; /* 0x004 */
    int idCounter;             /* 0x1104 last id handed out */
    int queueNum;              /* 0x1108 what cDvd_step does next */
    unsigned char state;       /* 0x110C 0 idle, 1 counting down */
    char unk110D[3];
    int timer; /* 0x1110 frames before state drops back to 0 */
} cDvd;        /* 0x1114 */

extern cDvd D_00583F20; /* the game's read queue */

extern cDvdJob* func_002017A8(cDvd* self);           /* take a free job */
extern int func_00201788(cDvd* self);                /* next job id */
extern void func_00201228(cDvd* self, cDvdJob* job); /* give a job back */
extern void func_00201290(cDvd* self);               /* start the next job */
extern void func_00324008(void* heap);               /* stop reading a file */
extern void FreeObjectSlot_2018F0(cDvd* self);       /* finish the running job */

/* Queue a read of file name into a buffer taken from heap and store the buffer
 * in *outBuf. Returns the job id (id when nonzero, else a new one), 0 on
 * failure. size, when nonzero, replaces the file's size in bytes. */
int cDvd_ReadAlloc(cDvd* self, const char* name, void** outBuf, struct cHeap* heap, int id, unsigned int size,
                   unsigned int arg70, unsigned int arg6C);

/* The same into buf, rounded up to 64 bytes. */
int cDvd_ReadToBuffer(cDvd* self, char* name, void* buf, int id, int size, int arg70, int arg6C);

/* 2 if job id is running, 1 if it is queued, 0 if unknown (or id is 0). */
int cDvd_Check(cDvd* self, int id);

/* Wait until job id is no longer pending: a frame at a time, or stepping the
 * queue. */
void cDvd_CheckWaitFrame(cDvd* self, int id);
void cDvd_CheckWait(cDvd* self, int id);

/* Cancel job id, running or queued. Returns 1 if one was found. */
int cDvd_cancel(cDvd* self, int id);

/* 1 if the file list has name. */
int cDvd_FileExist(cDvd* self, const char* name);

int GetField_110C_2019F8(cDvd* self); /* self's state byte */
unsigned char cDvd_stepState(cDvd* self);

/* One step of the queue: starts the next job, or finishes the running one when
 * its read is done. */
void cDvd_step(cDvd* self);

#ifdef __cplusplus
}
#endif

#endif
