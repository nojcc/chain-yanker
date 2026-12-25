// What the memory block needs from the system it runs on. Each system has its own file.
#ifndef MEMORY_PAGES_H
#define MEMORY_PAGES_H

#include <cstddef>

namespace Ps2Host {

// The size that every start and every size here has to be a multiple of.
std::size_t GetPageSize();

// Keeps a part of the address space. Nothing in it can be used yet. Returns false if something else is there.
bool ReservePages(void* start, std::size_t size);

// Makes a part of it usable, as zeros. One that already is stays as it is.
bool UsePages(void* start, std::size_t size);

// Makes several parts usable that are all the same memory.
bool SharePages(void* const* starts, int count, std::size_t size);

} // namespace Ps2Host

#endif
