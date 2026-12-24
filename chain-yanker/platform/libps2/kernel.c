/* The PS2's kernel. Its threads take turns: a thread runs until it blocks, or
 * makes one with a higher priority ready. A lower number is a higher priority,
 * and threads of the same priority run in the order they became ready.
 *
 * Each one is a thread of this system too, but only one of them runs at a time.
 * The others wait for their turn, so nothing here needs a lock. Only the thread
 * that has the turn may call these functions. */
#include "libps2/kernel.h"

#include <setjmp.h>
#include <stddef.h>

#include <SDL3/SDL.h>

#include "libps2/system.h"

enum { MAX_THREADS = 256, MAX_SEMAS = 256 };

/* The game's stacks are sized for the PS2, so threads don't run on them. */
enum { STACK_SIZE = 1024 * 1024 };

/* The PS2 starts the main thread at a higher priority than the game gives any
 * task. */
enum { MAIN_ID = 1, MAIN_PRIORITY = 1 };

typedef enum State { DORMANT, READY, SLEEPING, WAITING } State;

typedef struct Thread {
    State state;
    int priority;
    int wakeups;         /* calls to WakeupThread that SleepThread hasn't used */
    int sema;            /* what a WAITING thread waits for */
    unsigned long order; /* when it became ready or started to wait */
    Ps2ThreadParam param;
    void* arg;
    SDL_Thread* host; /* NULL until its first turn */
    SDL_Semaphore* turn;
    int stuck; /* made ready only because every thread was blocked */
    int ending;
    jmp_buf end;
    struct Thread* next; /* in sEnded */
} Thread;

typedef struct Sema {
    int used;
    int count;
    int max;
} Sema;

static Thread sMain;
static Thread* sThreads[MAX_THREADS]; /* by id, from MAIN_ID */
static Sema sSemas[MAX_SEMAS];
static Thread* sCurrent;
static Thread* sEnded; /* threads that ended themselves, still to be freed */
static unsigned long sOrder;

static void Start(void) {
    if (sCurrent != NULL) {
        return;
    }
    sMain.state = READY;
    sMain.priority = MAIN_PRIORITY;
    sMain.turn = SDL_CreateSemaphore(0);
    sThreads[MAIN_ID] = &sMain;
    sCurrent = &sMain;
}

static Thread* Find(int tid) {
    Start();
    return tid >= MAIN_ID && tid < MAX_THREADS ? sThreads[tid] : NULL;
}

static void Forget(const Thread* thread) {
    int i;
    for (i = MAIN_ID; i < MAX_THREADS; i++) {
        if (sThreads[i] == thread) {
            sThreads[i] = NULL;
        }
    }
}

/* Waits for the system's thread to finish. It must be about to. */
static void Join(Thread* thread) {
    if (thread->host != NULL) {
        SDL_WaitThread(thread->host, NULL);
        thread->host = NULL;
    }
}

static void Free(Thread* thread) {
    Join(thread);
    SDL_DestroySemaphore(thread->turn);
    SDL_free(thread);
}

static void FreeEnded(void) {
    while (sEnded != NULL) {
        Thread* thread = sEnded;
        sEnded = thread->next;
        Free(thread);
    }
}

static int SDLCALL Run(void* data) {
    Thread* self = data;
    SDL_WaitSemaphore(self->turn);
    if (setjmp(self->end) == 0) {
        if (!self->ending) {
            ((void (*)(void*))self->param.entry)(self->arg);
            ExitDeleteThread();
        }
    }
    return 0;
}

static void MakeReady(Thread* thread) {
    thread->state = READY;
    thread->order = ++sOrder;
}

/* The ready thread that should run next, or NULL. */
static Thread* Pick(void) {
    Thread* best = NULL;
    int i;
    for (i = MAIN_ID; i < MAX_THREADS; i++) {
        Thread* thread = sThreads[i];
        if (thread != NULL && thread->state == READY &&
            (best == NULL || thread->priority < best->priority ||
             (thread->priority == best->priority && thread->order < best->order))) {
            best = thread;
        }
    }
    return best;
}

/* Gives a thread its turn. Returns 0 if the system can't start it. */
static int GiveTurn(Thread* thread) {
    if (thread->host == NULL && thread != &sMain) {
        const SDL_PropertiesID props = SDL_CreateProperties();
        SDL_SetPointerProperty(props, SDL_PROP_THREAD_CREATE_ENTRY_FUNCTION_POINTER, (void*)Run);
        SDL_SetStringProperty(props, SDL_PROP_THREAD_CREATE_NAME_STRING, "PS2 thread");
        SDL_SetPointerProperty(props, SDL_PROP_THREAD_CREATE_USERDATA_POINTER, thread);
        SDL_SetNumberProperty(props, SDL_PROP_THREAD_CREATE_STACKSIZE_NUMBER, STACK_SIZE);
        thread->host = SDL_CreateThreadWithProperties(props);
        SDL_DestroyProperties(props);
        if (thread->host == NULL) {
            SDL_LogError(SDL_LOG_CATEGORY_SYSTEM, "Can't start a thread: %s", SDL_GetError());
            return 0;
        }
    }
    sCurrent = thread;
    SDL_SignalSemaphore(thread->turn);
    return 1;
}

/* Gives the thread that should run its turn and returns it. When every thread is
 * blocked, that's the main one: on the PS2 an interrupt could still wake one of
 * them, but here nothing can. */
static Thread* Switch(void) {
    Thread* self = sCurrent;
    Thread* next;
    for (;;) {
        next = Pick();
        if (next == NULL) {
            SDL_LogError(SDL_LOG_CATEGORY_SYSTEM, "Every PS2 thread is waiting");
            MakeReady(&sMain);
            sMain.stuck = 1;
            next = &sMain;
        }
        if (next == self || GiveTurn(next)) {
            return next;
        }
        next->state = DORMANT;
    }
}

/* Lets the thread that should run do so. The caller goes on when it gets its
 * next turn. Returns 0 if what it waits for can't happen. */
static int Reschedule(void) {
    Thread* self = sCurrent;
    int stuck;
    if (Switch() != self) {
        SDL_WaitSemaphore(self->turn);
        if (self->ending) {
            longjmp(self->end, 1);
        }
    }
    stuck = self->stuck;
    self->stuck = 0;
    return !stuck;
}

/* Runs a thread's last turn, in which it only leaves its code, and waits for it. */
static void End(Thread* thread) {
    if (thread->host != NULL) {
        thread->ending = 1;
        SDL_SignalSemaphore(thread->turn);
        Join(thread);
        thread->ending = 0;
    }
    thread->state = DORMANT;
}

int AddIntcHandler(int a, void* b, int c) {
    STAND_IN(AddIntcHandler);
    return -1;
}

int CreateThread(void* a0) {
    const Ps2ThreadParam* param = a0;
    int tid;
    STAND_IN(CreateThread);
    Start();
    FreeEnded();
    for (tid = MAIN_ID + 1; tid < MAX_THREADS; tid++) {
        if (sThreads[tid] == NULL) {
            Thread* thread = SDL_calloc(1, sizeof(*thread));
            if (thread == NULL) {
                return -1;
            }
            thread->param = *param;
            thread->priority = param->initPriority;
            thread->turn = SDL_CreateSemaphore(0);
            sThreads[tid] = thread;
            return tid;
        }
    }
    return -1;
}

int DeleteThread(int tid) {
    Thread* thread = Find(tid);
    STAND_IN(DeleteThread);
    if (thread == NULL || thread->state != DORMANT) {
        return -1;
    }
    Forget(thread);
    Free(thread);
    return tid;
}

void ExitDeleteThread(void) {
    Thread* self;
    STAND_IN(ExitDeleteThread);
    Start();
    self = sCurrent;
    if (self == &sMain) {
        SDL_LogError(SDL_LOG_CATEGORY_SYSTEM, "The main PS2 thread can't end");
        return;
    }
    Forget(self);
    self->next = sEnded;
    sEnded = self;
    Switch();
    longjmp(self->end, 1);
}

int TerminateThread(int tid) {
    Thread* thread = Find(tid);
    STAND_IN(TerminateThread);
    if (thread == NULL || thread == sCurrent || thread == &sMain || thread->state == DORMANT) {
        return -1;
    }
    End(thread);
    return tid;
}

int ChangeThreadPriority(int tid, int prio) {
    Thread* thread = Find(tid);
    int previous;
    STAND_IN(ChangeThreadPriority);
    if (thread == NULL) {
        return -1;
    }
    previous = thread->priority;
    thread->priority = prio;
    Reschedule();
    return previous;
}

int SleepThread(void) {
    STAND_IN(SleepThread);
    Start();
    if (sCurrent->wakeups > 0) {
        sCurrent->wakeups--;
        return 0;
    }
    sCurrent->state = SLEEPING;
    return Reschedule() ? 0 : -1;
}

int WakeupThread(int tid) {
    Thread* thread = Find(tid);
    STAND_IN(WakeupThread);
    if (thread == NULL || thread->state == DORMANT) {
        return -1;
    }
    if (thread->state != SLEEPING) {
        thread->wakeups++;
        return tid;
    }
    MakeReady(thread);
    Reschedule();
    return tid;
}

int CreateSema(void* p) {
    const Ps2SemaParam* param = p;
    int id;
    STAND_IN(CreateSema);
    for (id = 0; id < MAX_SEMAS; id++) {
        if (!sSemas[id].used) {
            sSemas[id].used = 1;
            sSemas[id].count = param->initCount;
            sSemas[id].max = param->maxCount;
            return id;
        }
    }
    return -1;
}

static Sema* FindSema(int id) {
    Start();
    return id >= 0 && id < MAX_SEMAS && sSemas[id].used ? &sSemas[id] : NULL;
}

int SignalSema(int sema) {
    Sema* found = FindSema(sema);
    Thread* first = NULL;
    int i;
    STAND_IN(SignalSema);
    if (found == NULL) {
        return -1;
    }
    for (i = MAIN_ID; i < MAX_THREADS; i++) {
        Thread* thread = sThreads[i];
        if (thread != NULL && thread->state == WAITING && thread->sema == sema &&
            (first == NULL || thread->order < first->order)) {
            first = thread;
        }
    }
    if (first != NULL) {
        MakeReady(first);
        Reschedule();
    } else if (found->count < found->max) {
        found->count++;
    } else {
        return -1;
    }
    return sema;
}

int WaitSema(int id) {
    Sema* sema = FindSema(id);
    STAND_IN(WaitSema);
    if (sema == NULL) {
        return -1;
    }
    if (sema->count > 0) {
        sema->count--;
        return id;
    }
    sCurrent->state = WAITING;
    sCurrent->sema = id;
    sCurrent->order = ++sOrder;
    return Reschedule() ? id : -1;
}

int Ps2_ThreadCount(void) {
    int count = 0;
    int i;
    for (i = MAIN_ID + 1; i < MAX_THREADS; i++) {
        count += sThreads[i] != NULL;
    }
    return count;
}

void Ps2_StopThreads(void) {
    int i;
    for (i = MAIN_ID + 1; i < MAX_THREADS; i++) {
        Thread* thread = sThreads[i];
        if (thread != NULL) {
            sThreads[i] = NULL;
            End(thread);
            Free(thread);
        }
    }
    FreeEnded();
    SDL_memset(sSemas, 0, sizeof(sSemas));
}

void FlushCache(int op) {
    STAND_IN(FlushCache);
}

void iFlushCache(int op) {
    STAND_IN(iFlushCache);
}

void func_003B0640(void* start, void* end) {
    STAND_IN(func_003B0640);
}

int EnableIntc(int cause) {
    STAND_IN(EnableIntc);
    return 0;
}

void StartThread(int a0, void* a1) {
    Thread* thread = Find(a0);
    STAND_IN(StartThread);
    if (thread == NULL || thread->state != DORMANT) {
        return;
    }
    thread->arg = a1;
    thread->priority = thread->param.initPriority;
    thread->wakeups = 0;
    MakeReady(thread);
    Reschedule();
}

void scePrintf(const char* fmt, ...) {
    STAND_IN(scePrintf);
}

void _InitSys(void) {
    STAND_IN(_InitSys);
}

void func_003B6820(int obj) {
    STAND_IN(func_003B6820);
}
