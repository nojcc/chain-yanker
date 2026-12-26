/* The macros of the decompilation's godhand/sync.h. Each stands for an instruction that
 * controls the PS2's processor: the barriers wait for memory, and the others turn
 * interrupts on and off, look after the cache, and read two of its registers. The port has
 * no use for any of them. Its caches need no help, and the stand-ins for the kernel see to
 * it that only one of the game's threads runs at a time. */
#ifndef CHAIN_YANKER_SYNC_H
#define CHAIN_YANKER_SYNC_H

#define GH_SYNC() ((void)0)
#define GH_SYNC_L() ((void)0)
#define GH_SYNC_P() ((void)0)
#define GH_EI() ((void)0)
#define GH_DI() ((void)0)
#define GH_CACHE(op, off, base) ((void)(base))

/* Interrupts are always off in this register. Code that turns them off waits for that. */
#define GH_MFC0_STATUS(v) ((void)((v) = 0))
#define GH_MFC0_TAGLO(v) ((void)((v) = 0))

#endif
