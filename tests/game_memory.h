// The PS2's memory, for tests that call the game's code or the functions it calls.
#ifndef TESTS_GAME_MEMORY_H
#define TESTS_GAME_MEMORY_H

#include <cstring>
#include <map>
#include <string>

#include "bindings/system.h"
#include "ps2/translated.h"
#include "ps2host/memory.h"

extern "C" {
#include "godhand/heapArena.h"
}

using Ps2Host::AddressOf;
using Ps2Host::Local;
using Ps2Host::Pointer;
using Ps2Host::PointerTo;

// Between the game's variables and the main thread's stack is room that nothing uses.
inline unsigned sNextMemory = 0x01000000;
inline unsigned sNextFunction = 0xD0000000;

// Makes room for some of these, as zeros. It's never given back.
template <typename T> T* Make(size_t count = 1) {
    T* const place = static_cast<T*>(PointerTo(sNextMemory));
    sNextMemory = (sNextMemory + static_cast<unsigned>(count * sizeof(T)) + 63) / 64 * 64;
    return place;
}

inline char* MakeText(const std::string& text) {
    return std::strcpy(Make<char>(text.size() + 1), text.c_str());
}

// Gives a function an address, for the game to call it by. It's always the same one for this function.
template <typename Result, typename... Arguments>
Pointer<Result(Arguments...)> Share(Result (*function)(Arguments...)) {
    static std::map<Ps2HostFunction, unsigned> addresses;
    unsigned& address = addresses[reinterpret_cast<Ps2HostFunction>(function)];
    if (address == 0) {
        address = sNextFunction;
        sNextFunction += 4;
        Ps2Host::AddFunction(address, reinterpret_cast<Ps2HostFunction>(function));
    }
    return {address};
}

// The variable at an address.
template <typename T> T& At(unsigned address) {
    return *static_cast<T*>(PointerTo(address));
}

// How much room is left in the heap that rooms use.
inline unsigned FreeSize() {
    unsigned size = 0;
    for (Pointer<cHeapBlk> block = D_00754220.head; block != nullptr; block = block->next) {
        size += block->freeSize;
    }
    return size;
}

// Gets the PS2 and the game's code ready.
inline bool StartPs2() {
    return Ps2_Start() && Ps2_AddTranslatedCode();
}

#endif
