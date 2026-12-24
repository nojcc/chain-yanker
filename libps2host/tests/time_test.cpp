#include "ps2host/time.h"

#include <SDL3/SDL.h>

#include "test.h"

using namespace Ps2Host;

static double Measure(int waits) {
    WaitForVerticalBlank();
    const Uint64 start = SDL_GetTicksNS();
    for (int i = 0; i < waits;) {
        i += WaitForVerticalBlank();
    }
    return static_cast<double>(SDL_GetTicksNS() - start) / SDL_NS_PER_SECOND;
}

// If the computer is busy just before the clock starts, the waits that make up for it are short. That doesn't happen
// every time, so this measures again.
static double Seconds(int waits, double least) {
    double seconds = Measure(waits);
    for (int i = 0; i < 4 && seconds <= least; i++) {
        seconds = Measure(waits);
    }
    return seconds;
}

static void TestRate() {
    const double least = 28.5 * 1001 / 60000;
    const double seconds = Seconds(30, least);
    CHECK(seconds > least && seconds < 5);
}

static void TestPal() {
    SetVideoMode(kPal);
    const double least = 28.5 / 50;
    const double seconds = Seconds(30, least);
    CHECK(seconds > least && seconds < 5);
}

static void TestLate() {
    // On a busy computer the pause can take so long that there are too many to make up for, so this tries again.
    int count = 0;
    Uint64 pause = 0;
    for (int i = 0; i < 20 && (i == 0 || pause > 100); i++) {
        WaitForVerticalBlank();
        const Uint64 start = SDL_GetTicks();
        SDL_Delay(70);
        count = WaitForVerticalBlank();
        pause = SDL_GetTicks() - start;
    }
    CHECK(count >= 4);
    SDL_Delay(400);
    CHECK(WaitForVerticalBlank() == 1); // too many to make up for
}

static void TestSkip() {
    SkipWaits(true);
    for (int i = 0; i < 100000; i++) {
        CHECK(WaitForVerticalBlank() == 1);
    }
    SkipWaits(false);
    const double least = 3.5 * 1001 / 60000;
    CHECK(Seconds(5, least) > least);
}

int main(int argc, char** argv) {
    const TestCase cases[] = {{"rate", TestRate}, {"pal", TestPal}, {"late", TestLate}, {"skip", TestSkip}};
    return RunCase(cases, argc, argv);
}
