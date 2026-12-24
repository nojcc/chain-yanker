#include "chainyanker/os.h"

#include <vector>

#include "test.h"

using namespace ChainYanker;

static std::vector<int> order;
static int gate; // never signalled, so waiting for it lets every other thread run

static void LetOthersRun() {
    CHECK(!WaitSemaphore(gate));
}

static void Note(void* number) {
    order.push_back(*static_cast<int*>(number));
}

static void TestOrder() {
    int numbers[] = {0, 1, 2, 3};
    gate = NewSemaphore(0, 1);
    int threads[4];
    const int priorities[] = {40, 30, 30, 20};
    for (int i = 0; i < 4; i++) {
        threads[i] = NewThread(Note, priorities[i]);
        CHECK(threads[i] != kNone);
    }
    CHECK(GetThreadCount() == 4);
    for (int i = 0; i < 4; i++) {
        CHECK(StartThread(threads[i], &numbers[i]));
        CHECK(!StartThread(threads[i], &numbers[i]));
    }
    CHECK(order.empty()); // the main thread's priority is higher
    int previous;
    CHECK(SetThreadPriority(threads[0], 10, &previous) && previous == 40);
    LetOthersRun();
    CHECK((order == std::vector<int>{0, 3, 1, 2}));
    CHECK(GetThreadCount() == 0);
    StopThreads(); // also collects the ones that ended
}

static int semaphore;

static void WaitThenNote(void* number) {
    CHECK(WaitSemaphore(semaphore));
    Note(number);
}

static void TestSemaphores() {
    int numbers[] = {0, 1};
    gate = NewSemaphore(0, 1);
    semaphore = NewSemaphore(1, 2);
    CHECK(SignalSemaphore(semaphore) && !SignalSemaphore(semaphore));
    CHECK(WaitSemaphore(semaphore) && WaitSemaphore(semaphore));
    for (int& number : numbers) {
        StartThread(NewThread(WaitThenNote, 20), &number);
    }
    LetOthersRun();
    CHECK(order.empty());
    CHECK(SignalSemaphore(semaphore));
    LetOthersRun();
    CHECK((order == std::vector<int>{0}));
    CHECK(SignalSemaphore(semaphore));
    LetOthersRun();
    CHECK((order == std::vector<int>{0, 1}));
    CHECK(!WaitSemaphore(kNone) && !SignalSemaphore(99));
    StopThreads(); // also collects the ones that ended
}

static void SleepThenNote(void* number) {
    CHECK(ChainYanker::SleepThread());
    Note(number);
}

static void TestSleep() {
    int number = 5;
    gate = NewSemaphore(0, 1);
    const int thread = NewThread(SleepThenNote, 20);
    CHECK(!WakeThread(thread)); // not started
    StartThread(thread, &number);
    LetOthersRun();
    CHECK(order.empty());
    CHECK(WakeThread(thread));
    LetOthersRun();
    CHECK((order == std::vector<int>{5}));
    CHECK(!WakeThread(thread));
    StopThreads(); // also collects the ones that ended
}

static void TestStop() {
    int number = 7;
    gate = NewSemaphore(0, 1);
    const int thread = NewThread(SleepThenNote, 20);
    StartThread(thread, &number);
    LetOthersRun();
    CHECK(!DeleteThread(thread)); // still running
    CHECK(StopThread(thread) && !StopThread(thread));
    CHECK(StartThread(thread, &number)); // from its beginning
    LetOthersRun();
    WakeThread(thread);
    LetOthersRun();
    CHECK((order == std::vector<int>{7}));

    StartThread(NewThread(SleepThenNote, 20), &number);
    LetOthersRun();
    CHECK(GetThreadCount() == 1);
    StopThreads();
    CHECK(GetThreadCount() == 0 && order.size() == 1);
    CHECK(!SignalSemaphore(gate));
}

int main(int argc, char** argv) {
    const TestCase cases[] = {
        {"order", TestOrder}, {"semaphores", TestSemaphores}, {"sleep", TestSleep}, {"stop", TestStop}};
    return RunCase(cases, argc, argv);
}
