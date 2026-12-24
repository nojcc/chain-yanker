#include "libps2/stand_in.h"

#include <SDL3/SDL.h>

/* Only the first call can take the lock, because nothing releases it. */
void Ps2_LogFirstCall(int* called, const char* name) {
    if (SDL_TryLockSpinlock(called)) {
        SDL_Log("PS2 stand-in: %s", name);
    }
}
