#include "bindings/system.h"

#include <iterator>

#include <SDL3/SDL_log.h>

#include "ps2host/memory.h"
#include "ps2host/record.h"

static const Ps2Host::Function kFunctions[] = {
#include "function_table.inc"
};

struct Part {
    unsigned int address, size;
};

// What the game reaches by address besides the main processor's own memory.
static constexpr Part kParts[] = {
    {0x10000000, 4},        // timer 0's counter, which nothing advances
    {0x12001000, 8},        // the graphics chip's status, of which sceGsSyncV keeps one bit up to date
    {0x1C000000, 0x200000}, // the I/O processor's memory
};

// As much as the console's development version has. The port's heaps take more room than the console's 32 MB.
static constexpr unsigned kMainSize = 128 << 20;

// At the end of the console's own 32 MB, which the game leaves free.
static constexpr Part kMainStack = {0x01F00000, 0x100000};

int Ps2_Start(void) {
    if (!Ps2Host::OpenMemory(kMainSize)) {
        return 0;
    }
    for (const Part& part : kParts) {
        if (!Ps2Host::AddMemory(part.address, part.size)) {
            return 0;
        }
    }
    Ps2Host::SetStack(kMainStack.address, kMainStack.size);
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
