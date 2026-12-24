#include "chainyanker/audio.h"

#include <atomic>

#include <SDL3/SDL.h>

#include "chainyanker/video.h"
#include "test.h"

using namespace ChainYanker;

static void Count(short* samples, void* count) {
    for (int i = 0; i < kSoundBlockLength * 2; i++) {
        CHECK(samples[i] == 0);
        samples[i] = 1;
    }
    ++*static_cast<std::atomic<int>*>(count);
}

static void WaitFor(const std::atomic<int>& count, int wanted) {
    for (int i = 0; i < 1000 && count < wanted; i++) {
        SDL_Delay(5);
    }
    CHECK(count >= wanted);
}

static void TestBlocks() {
    std::atomic<int> count = 0;
    RunHeadless();
    CHECK(OpenSound());
    SetSoundSource(Count, &count);
    WaitFor(count, 10);
    CloseSound();
    const int last = count;
    SDL_Delay(50);
    CHECK(count == last);
    SetSoundSource(nullptr, nullptr);
    SDL_Quit();
}

static void TestReplace() {
    std::atomic<int> first = 0, second = 0;
    RunHeadless();
    CHECK(OpenSound());
    SetSoundSource(Count, &first);
    WaitFor(first, 1);
    SetSoundSource(Count, &second);
    const int last = first;
    WaitFor(second, 3);
    CHECK(first == last);
    SetSoundSource(nullptr, nullptr);
    CloseSound();
    SDL_Quit();
}

int main(int argc, char** argv) {
    const TestCase cases[] = {{"blocks", TestBlocks}, {"replace", TestReplace}};
    return RunCase(cases, argc, argv);
}
