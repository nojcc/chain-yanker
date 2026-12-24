#include "chainyanker/time.h"

#include <SDL3/SDL.h>

static constexpr Uint64 kVblanks = 60000, kPeriodNs = 1001 * SDL_NS_PER_SECOND;
static constexpr Uint64 kMaxLate = 8;

static bool sSkip;
static bool sStarted;
static Uint64 sStart; // when vertical blank 0 was
static Uint64 sCount; // the last one that was reported

int ChainYanker::WaitForVerticalBlank() {
    if (sSkip) {
        return 1;
    }
    Uint64 now = SDL_GetTicksNS();
    if (!sStarted) {
        sStarted = true;
        sStart = now;
        sCount = 0;
    }
    const Uint64 next = sStart + (sCount + 1) * kPeriodNs / kVblanks;
    if (now < next) {
        SDL_DelayPrecise(next - now);
        now = SDL_GetTicksNS();
    }
    Uint64 late = 0;
    while (late <= kMaxLate && now >= sStart + (sCount + 2 + late) * kPeriodNs / kVblanks) {
        late++;
    }
    if (late > kMaxLate) {
        sStart = now;
        sCount = 0;
        return 1;
    }
    sCount += 1 + late;
    return static_cast<int>(1 + late);
}

void ChainYanker::SkipWaits(bool skip) {
    sSkip = skip;
    sStarted = false;
}
