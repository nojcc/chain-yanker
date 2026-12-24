#include "libps2/memcard.h"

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
    STAND_IN(sceMcOpen);
    return -1;
}

int sceMcMkdir(int port, int slot, const char* name) {
    STAND_IN(sceMcMkdir);
    return -1;
}

int sceMcClose(int fd) {
    STAND_IN(sceMcClose);
    return -1;
}

int sceMcSeek(int fd, int offset, int mode) {
    STAND_IN(sceMcSeek);
    return -1;
}

int sceMcRead(int fd, void* buf, int size) {
    STAND_IN(sceMcRead);
    return -1;
}

int sceMcSync(int mode, int* cmd, int* result) {
    STAND_IN(sceMcSync);
    return -1;
}

int sceMcGetInfo(int port, int slot, int* type, int* free, int* format) {
    STAND_IN(sceMcGetInfo);
    return -1;
}

int sceMcGetDir(int port, int slot, const char* name, unsigned int mode, int maxent, void* table) {
    STAND_IN(sceMcGetDir);
    return -1;
}

int sceMcChdir(int port, int slot, const char* name, char* pwd) {
    STAND_IN(sceMcChdir);
    return -1;
}

int sceMcFormat(int port, int slot) {
    STAND_IN(sceMcFormat);
    return -1;
}

int sceMcDelete(int port, int slot, const char* name) {
    STAND_IN(sceMcDelete);
    return -1;
}

int sceMcRename(int port, int slot, const char* from, const char* to) {
    STAND_IN(sceMcRename);
    return -1;
}

int sceMcUnformat(int port, int slot) {
    STAND_IN(sceMcUnformat);
    return -1;
}

int sceMcGetEntSpace(int port, int slot, const char* path) {
    STAND_IN(sceMcGetEntSpace);
    return -1;
}

int sceMcWriteFast(int fd, const void* buf, int size) {
    STAND_IN(sceMcWriteFast);
    return -1;
}
