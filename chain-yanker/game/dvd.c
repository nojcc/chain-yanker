/* The parts of cDvd, the queue that reads the game's files, that the port can't take from
 * the decompilation. */
#include "godhand/cDvd.h"

#include <stddef.h>

#include "bindings/cri.h"

/* What cDvd_step does next. */
enum { STEP_IDLE = 0, STEP_START = 1, STEP_POLL = 2 };

void cDvd_startJobHeap(cDvd* self, cDvdJob* job);

/* Starts the queued job with the highest arg6C, the first one if there are several. The
 * decompilation has no C for this. */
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

/* The status of the running job's file, as func_003244C8 returns it. If the last job's file
 * couldn't be opened, no job is running. The PS2 then reads from address 0x84, which the port
 * can't. func_003244C8 counts no file as finished, which makes the queue go on. */
int func_002018D0(cDvd* self) {
    return func_003244C8(self->cur != NULL ? self->cur->heap : NULL);
}

/* 0 while the queue isn't counting down. The decompilation's file for this doesn't
 * build. */
int GetField_110C_2019F8(cDvd* self) {
    return self->state;
}
