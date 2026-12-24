#include "bindings/memcard.h"

#include <stddef.h>

int sceMcInit(void) {
    STAND_IN(sceMcInit);
    return 0;
}

int sceMcEnd(void) {
    STAND_IN(sceMcEnd);
    return 0;
}

int sceMcOpen(int port, int slot, const char* name, int mode) {
    STAND_IN(sceMcOpen, ARG(port), ARG(slot), ARG(name), ARG(mode));
    return -1;
}

int sceMcMkdir(int port, int slot, const char* name) {
    STAND_IN(sceMcMkdir, ARG(port), ARG(slot), ARG(name));
    return -1;
}

int sceMcClose(int fd) {
    STAND_IN(sceMcClose, ARG(fd));
    return -1;
}

int sceMcSeek(int fd, int offset, int mode) {
    STAND_IN(sceMcSeek, ARG(fd), ARG(offset), ARG(mode));
    return -1;
}

int sceMcRead(int fd, void* buf, int size) {
    STAND_IN(sceMcRead, ARG(fd), ARG(buf), ARG(size));
    return -1;
}

int sceMcSync(int mode, int* cmd, int* result) {
    STAND_IN(sceMcSync, ARG(mode), ARG(cmd), ARG(result));
    return -1;
}

int sceMcGetInfo(int port, int slot, int* type, int* free, int* format) {
    STAND_IN(sceMcGetInfo, ARG(port), ARG(slot), ARG(type), ARG(free), ARG(format));
    return -1;
}

int sceMcGetDir(int port, int slot, const char* name, unsigned int mode, int maxent, void* table) {
    STAND_IN(sceMcGetDir, ARG(port), ARG(slot), ARG(name), ARG(mode), ARG(maxent), ARG(table));
    return -1;
}

int sceMcChdir(int port, int slot, const char* name, char* pwd) {
    STAND_IN(sceMcChdir, ARG(port), ARG(slot), ARG(name), ARG(pwd));
    return -1;
}

int sceMcFormat(int port, int slot) {
    STAND_IN(sceMcFormat, ARG(port), ARG(slot));
    return -1;
}

int sceMcDelete(int port, int slot, const char* name) {
    STAND_IN(sceMcDelete, ARG(port), ARG(slot), ARG(name));
    return -1;
}

int sceMcRename(int port, int slot, const char* from, const char* to) {
    STAND_IN(sceMcRename, ARG(port), ARG(slot), ARG(from), ARG(to));
    return -1;
}

int sceMcUnformat(int port, int slot) {
    STAND_IN(sceMcUnformat, ARG(port), ARG(slot));
    return -1;
}

int sceMcGetEntSpace(int port, int slot, const char* path) {
    STAND_IN(sceMcGetEntSpace, ARG(port), ARG(slot), ARG(path));
    return -1;
}

int sceMcWriteFast(int fd, const void* buf, int size) {
    STAND_IN(sceMcWriteFast, ARG(fd), ARG(buf), ARG(size));
    return -1;
}
