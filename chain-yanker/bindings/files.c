#include "bindings/files.h"

#include <stddef.h>

int sceCdSearchFile(sceCdlFILE* fp, const char* name) {
    STAND_IN(sceCdSearchFile, ARG(fp), ARG(name));
    return 0;
}

int sceCdSync(int mode) {
    STAND_IN(sceCdSync, ARG(mode));
    return 0;
}

int sceCdInit(int a0) {
    STAND_IN(sceCdInit, ARG(a0));
    return 0;
}

int sceCdDiskReady(int mode) {
    STAND_IN(sceCdDiskReady, ARG(mode));
    return 2;
}

int sceCdRead(unsigned int lbn, unsigned int sectors, void* buf, sceCdRMode* mode) {
    STAND_IN(sceCdRead, ARG(lbn), ARG(sectors), ARG(buf), ARG(mode));
    return 0;
}

int func_003999A8(void) {
    STAND_IN(func_003999A8);
    return 0;
}

int sceCdMmode(int media) {
    STAND_IN(sceCdMmode, ARG(media));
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
