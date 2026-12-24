/* Replaces the decompilation's godhand/cTaskWork.h. A task's argument, its stack
 * and its thread's parameters are pointers, or hold some, so they need more room
 * than the 4-byte words that the original gives them.
 *
 * docs/pointers.csv has the evidence for the corrected fields. */
#ifndef GODHAND_CTASKWORK_H
#define GODHAND_CTASKWORK_H

#include "ps2/kernel.h"

#define TASKWORK_NO_THREAD (-1)

/* The index of the semaphore in *owner, a cTaskManager: three fields, two of
 * them pointers, then 0x1C bytes. */
#define TASKWORK_SEMA_WORD ((int)(2 * sizeof(void*) + sizeof(int) + 0x1C) / (int)sizeof(int))

#define TASKFN_ARG1 1 /* kind: call fn with arg */

typedef struct cTaskWork {
    int* owner;             /* the manager */
    int tid;                /* TASKWORK_NO_THREAD when there is none */
    int unk08;              /* the size of the stack */
    unsigned short running; /* not 0 while the task is alive */
    unsigned short sleep;   /* frames left to sleep */
    void* unk10;            /* the stack */
    void (*fn)();           /* takes arg or nothing, depending on kind */
    void* arg;
    char unk1C[2];       /* the thread's priority */
    unsigned short kind; /* TASKFN_ARG1, or anything else for no argument */
    Ps2ThreadParam unk20;
    unsigned char attr; /* copied to each task that this one starts */
    char unk51[7];
} cTaskWork;

void cTaskWork_sleep(cTaskWork* self, unsigned short frames);
void cTaskWork_exit(cTaskWork* self);
void func_002D5890(cTaskWork* self, void (*fn)(void));
void TaskFnWork_runAndExit(cTaskWork* self);

#endif
