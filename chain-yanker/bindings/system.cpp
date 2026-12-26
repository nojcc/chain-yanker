#include "bindings/system.h"

#include <iterator>

#include <SDL3/SDL_log.h>

#include "ps2host/memory.h"
#include "ps2host/record.h"

static const Ps2Host::Function kFunctions[] = {
#include "function_table.inc"
};

// The I/O processor's memory, which the game reaches by address too.
static constexpr unsigned kIopStart = 0x1C000000, kIopSize = 0x200000;

// The main thread's stack is at the end of the console's own 32 MB, which the game leaves free.
static constexpr unsigned kStackStart = 0x01F00000, kStackSize = 0x100000;

int Ps2_Start(void) {
    if (!Ps2Host::OpenMemory(PS2_MAIN_SIZE) || !Ps2Host::AddMemory(kIopStart, kIopSize)) {
        return 0;
    }
    Ps2Host::SetStack(kStackStart, kStackSize);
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
