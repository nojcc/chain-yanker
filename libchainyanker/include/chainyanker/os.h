// Threads and semaphores, with the PS2 kernel's rules.
//
// Only one of the program's threads runs at a time: the one with the highest priority among those that aren't waiting.
// Threads of the same priority run in the order they became ready. The running thread changes only inside the functions
// declared here, so the threads need no locks between them.
//
// The thread that first calls one of these becomes the main thread. After that, only the program's own threads may.
#ifndef CHAINYANKER_OS_H
#define CHAINYANKER_OS_H

namespace ChainYanker {

typedef void (*ThreadEntry)(void* argument);

// Threads and semaphores are named by numbers. This one is never valid.
const int kNone = -1;

// Makes a thread that doesn't run yet. A lower number is a higher priority. Returns kNone when there's no room.
int NewThread(ThreadEntry entry, int priority);

// Starts a thread that is new or was stopped, from its beginning and at its first priority. It runs at once if its
// priority is higher than the caller's. It ends when its function returns.
bool StartThread(int thread, void* argument);

// Ends another thread wherever it is. It still exists and can be started again. The main thread can't be stopped.
bool StopThread(int thread);

// Removes a thread that is new or was stopped.
bool DeleteThread(int thread);

// Ends and removes the calling thread. It returns only on the main thread, which can't end.
void ExitThread();

// Sets previous, if given, to the priority before.
bool SetThreadPriority(int thread, int priority, int* previous);

// Waits until another thread calls WakeThread for this one. Calls made before it sleeps count too. Returns false if
// every thread was waiting, so nothing could have woken it. That only happens to the main thread.
bool SleepThread();
bool WakeThread(int thread);

// Counts from initial up to maximum. Returns kNone when there's no room.
int NewSemaphore(int initial, int maximum);

// Lets through the thread that has waited longest, or counts up. Returns false if it's at its maximum.
bool SignalSemaphore(int semaphore);

// Counts down, or waits at 0. Returns false in the same case as SleepThread, or if there is no such semaphore.
bool WaitSemaphore(int semaphore);

// Threads that exist, without the main one.
int GetThreadCount();

// Ends and removes every thread but the caller, which has to be the main one, and removes every semaphore.
void StopThreads();

} // namespace ChainYanker

#endif
