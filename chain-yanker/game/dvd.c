/* The parts of cDvd, the queue that reads the game's files, that the port can't
 * take from the decompilation. func_00201290 has no matching C code there. The
 * others use the structs by their offsets on the PS2. */
#include "godhand/cDvd.h"

#include <stddef.h>

#include "game/decomp.h"

/* What cDvd_step does next. */
enum { STEP_IDLE = 0, STEP_START = 1, STEP_POLL = 2 };

char* func_002A9648(void* heap, char* data, unsigned int size);

cDvd D_00583F20;

/* Starts the queued job with the highest arg6C, the first one if there are
 * several. */
void func_00201290(cDvd* self) {
    cDvdJob* jobs = self->job;
    int i;
    int j;

    /* Close the gaps between queued jobs. */
    for (i = 0; i < CDVD_JOB_NUM; i++) {
        if (jobs[i].state != 0) {
            continue;
        }
        for (j = i + 1; j < CDVD_JOB_NUM && jobs[j].state == 0; j++) {
        }
        if (j == CDVD_JOB_NUM) {
            break;
        }
        jobs[i] = jobs[j];
        func_00201228(self, &jobs[j]);
    }

    /* Sort them. */
    for (i = 0; i < CDVD_JOB_NUM - 1 && jobs[i].state != 0; i++) {
        cDvdJob* best = &jobs[i];
        for (j = i + 1; j < CDVD_JOB_NUM; j++) {
            if (jobs[j].state != 0 && (unsigned int)best->arg6C < (unsigned int)jobs[j].arg6C) {
                best = &jobs[j];
            }
        }
        if (best != &jobs[i]) {
            const cDvdJob job = jobs[i];
            jobs[i] = *best;
            *best = job;
        }
    }

    if (jobs[0].state == 0) {
        self->queueNum = STEP_IDLE;
        return;
    }
    self->cur = &jobs[0];
    cDvd_startJobHeap(self, &jobs[0]);
    self->queueNum = STEP_POLL;
}

/* An idle queue starts the next job in the next step if there is one. */
void func_00201250(cDvd* self) {
    int i;
    for (i = 0; i < CDVD_JOB_NUM; i++) {
        if (self->job[i].state != 0) {
            self->queueNum = STEP_START;
            return;
        }
    }
}

/* If the last job's file couldn't be opened, no job is running. The PS2 then
 * reads from address 0x84. func_003244C8 counts no file as finished, which makes
 * the queue go on. */
int func_002018D0(cDvd* self) {
    return func_003244C8(self->cur != NULL ? self->cur->heap : NULL);
}

/* Finishes the running job: closes its file and shrinks its buffer, which was
 * rounded up to whole sectors, to the file's size. */
void FreeObjectSlot_2018F0(cDvd* self) {
    cDvdJob* job = self->cur;
    if (job == NULL) {
        return;
    }
    ADXF_Close(job->heap);
    job->heap = NULL;
    if (job->align != NULL) {
        func_002A9648(job->align, job->buf, (unsigned int)job->size);
    }
    func_00201228(self, job);
    self->cur = NULL;
}

/* 0 while the queue isn't counting down. The decompilation's file for this doesn't
 * build. */
int GetField_110C_2019F8(cDvd* self) {
    return self->state;
}
