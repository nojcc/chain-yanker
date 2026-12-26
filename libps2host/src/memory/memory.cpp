#include "ps2host/memory.h"

#include <algorithm>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <iterator>
#include <memory>
#include <vector>

#include <SDL3/SDL_log.h>

#include "memory/pages.h"
#include "ps2host/record.h"

#if defined(__has_feature)
#if __has_feature(address_sanitizer)
#define CHECKS_ADDRESSES
#include <sanitizer/asan_interface.h>
#endif
#endif

namespace Ps2Host {
namespace {

constexpr std::size_t kBlockSize = std::size_t{1} << 32;
constexpr unsigned kMegabyte = 1 << 20;
constexpr unsigned kMostMain = 256 * kMegabyte;
constexpr unsigned kSystemSize = kMegabyte;
constexpr unsigned kMirrors[] = {0, 0x20000000, 0x30000000};
constexpr unsigned kScratchpad = 0x70000000;
constexpr unsigned kScratchpadSize = 16 * 1024;

struct Part {
    unsigned address;
    unsigned size;
};
std::vector<Part> parts; // that can be used
bool isOpen;

// A table for each 64 KB of the block that has a function.
constexpr int kTableSize = 0x10000 / 4;
std::unique_ptr<Ps2HostFunction[]> functions[0x10000];

// The calling thread's stack: from where it starts to what is still free.
thread_local unsigned stackStart, stackEnd;

long long DoNothing() {
    return 0;
}

} // namespace

bool OpenMemory(unsigned int mainSize) {
    if (isOpen) {
        return true;
    }
    if (mainSize <= kSystemSize || mainSize > kMostMain || mainSize % kMegabyte != 0) {
        SDL_LogError(SDL_LOG_CATEGORY_SYSTEM, "Main memory can't have %u bytes", mainSize);
        return false;
    }
    if (!ReservePages(reinterpret_cast<void*>(PS2HOST_MEMORY), kBlockSize)) {
        SDL_LogError(SDL_LOG_CATEGORY_SYSTEM, "Something else is where the console's memory should go");
        return false;
    }
    void* starts[std::size(kMirrors)];
    for (std::size_t i = 0; i < std::size(kMirrors); i++) {
        starts[i] = PointerTo(kMirrors[i] + kSystemSize);
    }
    if (!SharePages(starts, std::size(kMirrors), mainSize - kSystemSize)) {
        SDL_LogError(SDL_LOG_CATEGORY_SYSTEM, "Can't make the console's main memory");
        return false;
    }
    for (const unsigned mirror : kMirrors) {
        parts.push_back({mirror + kSystemSize, mainSize - kSystemSize});
    }
    isOpen = AddMemory(kScratchpad, kScratchpadSize);
    return isOpen;
}

bool AddMemory(unsigned int address, unsigned int size) {
    if (size != 0 && HasMemory(address, size)) {
        return true;
    }
    const std::size_t page = GetPageSize();
    const std::size_t start = address / page * page;
    const std::size_t end = (std::size_t{address} + size + page - 1) / page * page;
    if (size == 0 || end > kBlockSize || !UsePages(reinterpret_cast<void*>(PS2HOST_MEMORY + start), end - start)) {
        SDL_LogError(SDL_LOG_CATEGORY_SYSTEM, "Can't add %u bytes of memory at 0x%08X", size, address);
        return false;
    }
    parts.push_back({address, size});
    return true;
}

bool HasMemory(unsigned int address, unsigned int size) {
    for (const Part& part : parts) {
        if (address >= part.address && address - part.address <= part.size &&
            size <= part.size - (address - part.address)) {
            return true;
        }
    }
    return false;
}

unsigned int AddressOf(const volatile void* pointer) {
    if (pointer == nullptr) {
        return 0;
    }
    const std::uintptr_t offset = reinterpret_cast<std::uintptr_t>(pointer) - PS2HOST_MEMORY;
    if (offset >= kBlockSize) {
        SDL_LogCritical(SDL_LOG_CATEGORY_SYSTEM, "%p isn't in the console's memory, so it has no address", pointer);
        std::abort();
    }
    return static_cast<unsigned>(offset);
}

bool AddFunction(unsigned int address, Ps2HostFunction function) {
    std::unique_ptr<Ps2HostFunction[]>& table = functions[address >> 16];
    if (!table) {
        table = std::make_unique<Ps2HostFunction[]>(kTableSize);
    }
    Ps2HostFunction& place = table[(address & 0xFFFF) / 4];
    if (address % 4 != 0 || (place != nullptr && place != function)) {
        return false;
    }
    place = function;
    return true;
}

void SetStack(unsigned int address, unsigned int size) {
    stackStart = (address + 15) & ~15u;
    stackEnd = std::max((address + size) & ~15u, stackStart);
#ifdef CHECKS_ADDRESSES
    // A thread that was stopped never left its frames, so their guards are still here.
    __asan_unpoison_memory_region(PointerTo(stackStart), stackEnd - stackStart);
#endif
}

} // namespace Ps2Host

using namespace Ps2Host;

Ps2HostFunction Ps2Host_GetFunction(unsigned int address) {
    const std::unique_ptr<Ps2HostFunction[]>& table = functions[address >> 16];
    if (table && address % 4 == 0 && table[(address & 0xFFFF) / 4] != nullptr) {
        return table[(address & 0xFFFF) / 4];
    }
    char name[16];
    std::snprintf(name, sizeof(name), "0x%08X", address);
    CallRecord record;
    if (!GetCallRecord(name, &record)) {
        SDL_LogWarn(SDL_LOG_CATEGORY_APPLICATION, "There is no function at %s to call", name);
    }
    RecordCall(name, nullptr, 0);
    return reinterpret_cast<Ps2HostFunction>(DoNothing);
}

Ps2HostFrame Ps2Host_EnterFrame(unsigned int size) {
    const unsigned end = stackEnd;
    if (size > end - stackStart) {
        SDL_LogCritical(SDL_LOG_CATEGORY_SYSTEM, "A thread needs %u bytes, but its stack only has %u left", size,
                        end - stackStart);
        std::abort();
    }
    stackEnd = (end - size) & ~15u;
    return {stackEnd, end};
}

void Ps2Host_LeaveFrame(const Ps2HostFrame* frame) {
#ifdef CHECKS_ADDRESSES
    __asan_unpoison_memory_region(PointerTo(frame->address), frame->end - frame->address);
#endif
    stackEnd = frame->end;
}
