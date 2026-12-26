#include "memory/pages.h"

#include <sys/mman.h>
#include <unistd.h>

namespace Ps2Host {

std::size_t GetPageSize() {
    return static_cast<std::size_t>(sysconf(_SC_PAGESIZE));
}

bool ReservePages(void* start, std::size_t size) {
    // Without MAP_FIXED, this doesn't replace what is there, but gives another place.
    void* const place = mmap(start, size, PROT_NONE, MAP_PRIVATE | MAP_ANON | MAP_NORESERVE, -1, 0);
    if (place != MAP_FAILED && place != start) {
        munmap(place, size);
    }
    return place == start;
}

bool UsePages(void* start, std::size_t size) {
    return mprotect(start, size, PROT_READ | PROT_WRITE) == 0;
}

} // namespace Ps2Host
