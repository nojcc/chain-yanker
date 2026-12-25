/* The thread functions that the files from external/libmpeg2 call. The decoder is only ever
 * told to use one thread, so there is nothing to lock or to wait for. */
#include <stdlib.h>

#include "iv_datatypedef.h"
#include "ithread.h"

/* The decoder allocates this much for each thread, lock and condition. */
enum { OBJECT_SIZE = 16 };

UWORD32 ithread_get_handle_size(void)
{
    return OBJECT_SIZE;
}

UWORD32 ithread_get_mutex_lock_size(void)
{
    return OBJECT_SIZE;
}

WORD32 ithread_get_cond_struct_size(void)
{
    return OBJECT_SIZE;
}

/* The decoder doesn't check whether this worked, and would then wait forever. */
WORD32 ithread_create(void *thread, void *attribute, void *start, void *argument)
{
    (void)thread, (void)attribute, (void)start, (void)argument;
    abort();
}

WORD32 ithread_join(void *thread, void **value)
{
    (void)thread, (void)value;
    return 0;
}

void ithread_yield(void)
{
}

WORD32 ithread_mutex_init(void *mutex)
{
    (void)mutex;
    return 0;
}

WORD32 ithread_mutex_destroy(void *mutex)
{
    (void)mutex;
    return 0;
}

WORD32 ithread_mutex_lock(void *mutex)
{
    (void)mutex;
    return 0;
}

WORD32 ithread_mutex_unlock(void *mutex)
{
    (void)mutex;
    return 0;
}

WORD32 ithread_cond_init(void *condition)
{
    (void)condition;
    return 0;
}

WORD32 ithread_cond_destroy(void *condition)
{
    (void)condition;
    return 0;
}

WORD32 ithread_cond_wait(void *condition, void *mutex)
{
    (void)condition, (void)mutex;
    return 0;
}

WORD32 ithread_cond_signal(void *condition)
{
    (void)condition;
    return 0;
}
