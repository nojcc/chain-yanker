/* The parameters of the PS2 kernel's functions. */
#ifndef PS2_KERNEL_H
#define PS2_KERNEL_H

/* What CreateThread takes. The PS2's version has more fields, which only
 * ReferThreadStatus fills in. The function, the stack and gp are addresses. */
typedef struct Ps2ThreadParam {
    int status;
    unsigned int entry;
    unsigned int stack;
    int stackSize;
    unsigned int gp;
    int initPriority;
} Ps2ThreadParam;

/* What CreateSema takes. */
typedef struct Ps2SemaParam {
    int currentCount;
    int maxCount;
    int initCount;
    int numWaitThreads;
    unsigned int attr;
    unsigned int option;
} Ps2SemaParam;

#endif
