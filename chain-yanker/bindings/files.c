#include "bindings/files.h"

#include <stddef.h>

int sceCdSearchFile(void* a0, const char* a1) {
    STAND_IN(sceCdSearchFile, ARG(a0), ARG(a1));
    return 0;
}

int sceCdSync(int mode) {
    STAND_IN(sceCdSync, ARG(mode));
    return 0;
}

int func_00399008(int a0) {
    STAND_IN(func_00399008, ARG(a0));
    return 0;
}

int sceCdDiskReady(int mode) {
    STAND_IN(sceCdDiskReady, ARG(mode));
    return 2;
}

int sceCdRead(unsigned int lbn, unsigned int sectors, void* buf, void* mode) {
    STAND_IN(sceCdRead, ARG(lbn), ARG(sectors), ARG(buf), ARG(mode));
    return 0;
}

int func_003999A8(void) {
    STAND_IN(func_003999A8);
    return 0;
}

int func_00399BD8(int media) {
    STAND_IN(func_00399BD8, ARG(media));
    return 0;
}

int sceCdReadClock(void* rtc) {
    STAND_IN(sceCdReadClock, ARG(rtc));
    return 0;
}

int sceFsReset(void) {
    STAND_IN(sceFsReset);
    return 0;
}

int sceOpen(const char* name, int flags, ...) {
    STAND_IN(sceOpen, ARG(name), ARG(flags));
    return -1;
}

int sceWrite(int fd, const void* buf, int size) {
    STAND_IN(sceWrite, ARG(fd), ARG(buf), ARG(size));
    return -1;
}
