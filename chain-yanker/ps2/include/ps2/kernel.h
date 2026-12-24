/* The parameters of the PS2 kernel's functions, with room for 8-byte pointers. */
#ifndef PS2_KERNEL_H
#define PS2_KERNEL_H

/* What CreateThread takes. The PS2's version has more fields, which only
 * ReferThreadStatus fills in. */
typedef struct Ps2ThreadParam {
    int status;
    void* entry;
    void* stack;
    int stackSize;
    void* gp;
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
