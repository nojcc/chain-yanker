#ifndef BINDINGS_MEMCARD_H
#define BINDINGS_MEMCARD_H

#include "bindings/stand_in.h"

PS2_BEGIN_DECLS

PS2_UNCONFIRMED int sceMcInit(void);
PS2_UNCONFIRMED int sceMcEnd(void);
PS2_UNCONFIRMED int sceMcOpen(int port, int slot, const char* name, int mode);
PS2_UNCONFIRMED int sceMcMkdir(int port, int slot, const char* name);
PS2_UNCONFIRMED int sceMcClose(int fd);
PS2_UNCONFIRMED int sceMcSeek(int fd, int offset, int mode);
PS2_UNCONFIRMED int sceMcRead(int fd, void* buf, int size);
PS2_UNCONFIRMED int sceMcSync(int mode, int* cmd, int* result);
PS2_UNCONFIRMED int sceMcGetInfo(int port, int slot, int* type, int* free, int* format);
PS2_UNCONFIRMED int sceMcGetDir(int port, int slot, const char* name, unsigned int mode, int maxent, void* table);
PS2_UNCONFIRMED int sceMcChdir(int port, int slot, const char* name, char* pwd);
PS2_UNCONFIRMED int sceMcFormat(int port, int slot);
PS2_UNCONFIRMED int sceMcDelete(int port, int slot, const char* name);
PS2_UNCONFIRMED int sceMcRename(int port, int slot, const char* from, const char* to);
PS2_UNCONFIRMED int sceMcUnformat(int port, int slot);
PS2_UNCONFIRMED int sceMcGetEntSpace(int port, int slot, const char* path);
PS2_UNCONFIRMED int sceMcWriteFast(int fd, const void* buf, int size);

PS2_END_DECLS

#endif
