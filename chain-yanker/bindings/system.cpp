#include "bindings/system.h"

#include <cstdio>
#include <cstdlib>
#include <iterator>

#include <SDL3/SDL_log.h>

#include "ps2host/memory.h"
#include "ps2host/record.h"

static const Ps2Host::Function kFunctions[] = {
#include "function_table.inc"
};

// The main thread's stack is after the console's own memory, because the port's code needs more room than the game's.
static constexpr unsigned kStackSize = PS2_MAIN_SIZE - PS2_GAME_SIZE;

int Ps2_Start(void) {
    if (!Ps2Host::OpenMemory(PS2_MAIN_SIZE)) {
        return 0;
    }
    Ps2Host::SetStack(PS2_GAME_SIZE, kStackSize);
    Ps2Host::SetFunctions(kFunctions, static_cast<int>(std::size(kFunctions)));
    return 1;
}

void Ps2_Log(const char* format, const char* text) {
    SDL_LogMessage(SDL_LOG_CATEGORY_APPLICATION, SDL_LOG_PRIORITY_INFO, format, text);
}

void Ps2_LogWarning(const char* text) {
    SDL_LogWarn(SDL_LOG_CATEGORY_APPLICATION, "%s", text);
}

void Ps2_LogError(const char* text) {
    SDL_LogError(SDL_LOG_CATEGORY_APPLICATION, "%s", text);
}

void Ps2_StopFor(const char* name) {
    SDL_LogError(SDL_LOG_CATEGORY_APPLICATION, "The game can't go on without %s, which isn't in the port yet", name);
    std::fflush(nullptr);
    std::_Exit(1); // the game's threads may be anywhere
}

void Ps2_LogLeftOut(const char* name) {
    SDL_LogDebug(SDL_LOG_CATEGORY_APPLICATION, "Not in the port yet: %s", name);
}
