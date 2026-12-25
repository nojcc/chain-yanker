#include "memory/pages.h"

#include <cstdio>

#include <fcntl.h>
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

bool SharePages(void* const* starts, int count, std::size_t size) {
    // The name is gone again at once. Only the process's number is in it, so it can't be in use.
    char name[32];
    std::snprintf(name, sizeof(name), "/ps2host-%ld", static_cast<long>(getpid()));
    const int file = shm_open(name, O_RDWR | O_CREAT | O_EXCL, 0600);
    if (file == -1) {
        return false;
    }
    shm_unlink(name);
    bool isDone = ftruncate(file, static_cast<off_t>(size)) == 0;
    for (int i = 0; i < count && isDone; i++) {
        isDone = mmap(starts[i], size, PROT_READ | PROT_WRITE, MAP_SHARED | MAP_FIXED, file, 0) == starts[i];
    }
    close(file);
    return isDone;
}

} // namespace Ps2Host
