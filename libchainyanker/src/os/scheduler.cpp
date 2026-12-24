// Each of the program's threads is a thread of the host too. The ones that don't have the turn wait for it, so nothing
// here needs a lock.
#include "chainyanker/os.h"

#include <csetjmp>

#include <SDL3/SDL.h>

namespace ChainYanker {
namespace {

constexpr int MAX_THREADS = 256, MAX_SEMAS = 256;

// Large enough for any host. A program's own stacks are sized for the PS2.
constexpr int STACK_SIZE = 1024 * 1024;

// Higher than programs give the threads they start.
constexpr int MAIN_ID = 1, MAIN_PRIORITY = 1;

enum State { DORMANT, READY, SLEEPING, WAITING };

struct Thread {
    State state;
    int priority;
    int wakeups;         // calls to WakeThread that SleepThread hasn't used
    int sema;            // what a WAITING thread waits for
    unsigned long order; // when it became ready or started to wait
    ThreadEntry entry;
    int firstPriority;
    void* arg;
    SDL_Thread* host; // nullptr until its first turn
    SDL_Semaphore* turn;
    int stuck; // made ready only because every thread was blocked
    int ending;
    jmp_buf end;
    struct Thread* next; // in sEnded
};

struct Sema {
    bool used;
    int count;
    int max;
};

Thread sMain;
Thread* sThreads[MAX_THREADS]; // by id, from MAIN_ID
Sema sSemas[MAX_SEMAS];
Thread* sCurrent;
Thread* sEnded; // threads that ended themselves, still to be freed
unsigned long sOrder;

void Start() {
    if (sCurrent != nullptr) {
        return;
    }
    sMain.state = READY;
    sMain.priority = MAIN_PRIORITY;
    sMain.turn = SDL_CreateSemaphore(0);
    sThreads[MAIN_ID] = &sMain;
    sCurrent = &sMain;
}

Thread* Find(int tid) {
    Start();
    return tid >= MAIN_ID && tid < MAX_THREADS ? sThreads[tid] : nullptr;
}

void Forget(const Thread* thread) {
    int i;
    for (i = MAIN_ID; i < MAX_THREADS; i++) {
        if (sThreads[i] == thread) {
            sThreads[i] = nullptr;
        }
    }
}

// Waits for the system's thread to finish. It must be about to.
void Join(Thread* thread) {
    if (thread->host != nullptr) {
        SDL_WaitThread(thread->host, nullptr);
        thread->host = nullptr;
    }
}

void Free(Thread* thread) {
    Join(thread);
    SDL_DestroySemaphore(thread->turn);
    delete thread;
}

void FreeEnded() {
    while (sEnded != nullptr) {
        Thread* thread = sEnded;
        sEnded = thread->next;
        Free(thread);
    }
}

int SDLCALL Run(void* data) {
    Thread* self = static_cast<Thread*>(data);
    SDL_WaitSemaphore(self->turn);
    if (setjmp(self->end) == 0) {
        if (!self->ending) {
            self->entry(self->arg);
            ExitThread();
        }
    }
    return 0;
}

void MakeReady(Thread* thread) {
    thread->state = READY;
    thread->order = ++sOrder;
}

// The ready thread that should run next, or nullptr.
Thread* Pick() {
    Thread* best = nullptr;
    int i;
    for (i = MAIN_ID; i < MAX_THREADS; i++) {
        Thread* thread = sThreads[i];
        if (thread != nullptr && thread->state == READY &&
            (best == nullptr || thread->priority < best->priority ||
             (thread->priority == best->priority && thread->order < best->order))) {
            best = thread;
        }
    }
    return best;
}

// Gives a thread its turn. Returns 0 if the system can't start it.
int GiveTurn(Thread* thread) {
    if (thread->host == nullptr && thread != &sMain) {
        const SDL_PropertiesID props = SDL_CreateProperties();
        SDL_SetPointerProperty(props, SDL_PROP_THREAD_CREATE_ENTRY_FUNCTION_POINTER, reinterpret_cast<void*>(Run));
        SDL_SetStringProperty(props, SDL_PROP_THREAD_CREATE_NAME_STRING, "Program thread");
        SDL_SetPointerProperty(props, SDL_PROP_THREAD_CREATE_USERDATA_POINTER, thread);
        SDL_SetNumberProperty(props, SDL_PROP_THREAD_CREATE_STACKSIZE_NUMBER, STACK_SIZE);
        thread->host = SDL_CreateThreadWithProperties(props);
        SDL_DestroyProperties(props);
        if (thread->host == nullptr) {
            SDL_LogError(SDL_LOG_CATEGORY_SYSTEM, "Can't start a thread: %s", SDL_GetError());
            return 0;
        }
    }
    sCurrent = thread;
    SDL_SignalSemaphore(thread->turn);
    return 1;
}

// Gives the thread that should run its turn and returns it. When every thread is
// blocked, that's the main one: on the PS2 an interrupt could still wake one of
// them, but here nothing can.
Thread* Switch() {
    Thread* self = sCurrent;
    Thread* next;
    for (;;) {
        next = Pick();
        if (next == nullptr) {
            SDL_LogError(SDL_LOG_CATEGORY_SYSTEM, "Every thread is waiting");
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

// Lets the thread that should run do so. The caller goes on when it gets its
// next turn. Returns 0 if what it waits for can't happen.
int Reschedule() {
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

// Runs a thread's last turn, in which it only leaves its code, and waits for it.
void End(Thread* thread) {
    if (thread->host != nullptr) {
        thread->ending = 1;
        SDL_SignalSemaphore(thread->turn);
        Join(thread);
        thread->ending = 0;
    }
    thread->state = DORMANT;
}

Sema* FindSema(int id) {
    Start();
    return id >= 0 && id < MAX_SEMAS && sSemas[id].used ? &sSemas[id] : nullptr;
}

} // namespace

int NewThread(ThreadEntry entry, int priority) {
    Start();
    FreeEnded();
    for (int id = MAIN_ID + 1; id < MAX_THREADS; id++) {
        if (sThreads[id] == nullptr) {
            Thread* thread = new Thread();
            thread->entry = entry;
            thread->priority = thread->firstPriority = priority;
            thread->turn = SDL_CreateSemaphore(0);
            sThreads[id] = thread;
            return id;
        }
    }
    return kNone;
}

bool StartThread(int id, void* argument) {
    Thread* thread = Find(id);
    if (thread == nullptr || thread->state != DORMANT) {
        return false;
    }
    thread->arg = argument;
    thread->priority = thread->firstPriority;
    thread->wakeups = 0;
    MakeReady(thread);
    Reschedule();
    return true;
}

bool StopThread(int id) {
    Thread* thread = Find(id);
    if (thread == nullptr || thread == sCurrent || thread == &sMain || thread->state == DORMANT) {
        return false;
    }
    End(thread);
    return true;
}

bool DeleteThread(int id) {
    Thread* thread = Find(id);
    if (thread == nullptr || thread->state != DORMANT) {
        return false;
    }
    Forget(thread);
    Free(thread);
    return true;
}

void ExitThread() {
    Start();
    Thread* self = sCurrent;
    if (self == &sMain) {
        SDL_LogError(SDL_LOG_CATEGORY_SYSTEM, "The main thread can't end");
        return;
    }
    Forget(self);
    self->next = sEnded;
    sEnded = self;
    Switch();
    longjmp(self->end, 1);
}

bool SetThreadPriority(int id, int priority, int* previous) {
    Thread* thread = Find(id);
    if (thread == nullptr) {
        return false;
    }
    if (previous != nullptr) {
        *previous = thread->priority;
    }
    thread->priority = priority;
    Reschedule();
    return true;
}

bool SleepThread() {
    Start();
    if (sCurrent->wakeups > 0) {
        sCurrent->wakeups--;
        return true;
    }
    sCurrent->state = SLEEPING;
    return Reschedule();
}

bool WakeThread(int id) {
    Thread* thread = Find(id);
    if (thread == nullptr || thread->state == DORMANT) {
        return false;
    }
    if (thread->state != SLEEPING) {
        thread->wakeups++;
        return true;
    }
    MakeReady(thread);
    Reschedule();
    return true;
}

int NewSemaphore(int initial, int maximum) {
    for (int id = 0; id < MAX_SEMAS; id++) {
        if (!sSemas[id].used) {
            sSemas[id] = {true, initial, maximum};
            return id;
        }
    }
    return kNone;
}

bool SignalSemaphore(int id) {
    Sema* sema = FindSema(id);
    if (sema == nullptr) {
        return false;
    }
    Thread* first = nullptr;
    for (int i = MAIN_ID; i < MAX_THREADS; i++) {
        Thread* thread = sThreads[i];
        if (thread != nullptr && thread->state == WAITING && thread->sema == id &&
            (first == nullptr || thread->order < first->order)) {
            first = thread;
        }
    }
    if (first != nullptr) {
        MakeReady(first);
        Reschedule();
        return true;
    }
    if (sema->count >= sema->max) {
        return false;
    }
    sema->count++;
    return true;
}

bool WaitSemaphore(int id) {
    Sema* sema = FindSema(id);
    if (sema == nullptr) {
        return false;
    }
    if (sema->count > 0) {
        sema->count--;
        return true;
    }
    sCurrent->state = WAITING;
    sCurrent->sema = id;
    sCurrent->order = ++sOrder;
    return Reschedule();
}

int GetThreadCount() {
    int count = 0;
    for (int i = MAIN_ID + 1; i < MAX_THREADS; i++) {
        count += sThreads[i] != nullptr;
    }
    return count;
}

void StopThreads() {
    for (int i = MAIN_ID + 1; i < MAX_THREADS; i++) {
        Thread* thread = sThreads[i];
        if (thread != nullptr) {
            sThreads[i] = nullptr;
            End(thread);
            Free(thread);
        }
    }
    FreeEnded();
    SDL_memset(sSemas, 0, sizeof(sSemas));
}

} // namespace ChainYanker
