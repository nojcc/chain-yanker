#ifndef BINDINGS_FILES_H
#define BINDINGS_FILES_H

#include "bindings/stand_in.h"

PS2_BEGIN_DECLS

#define sceCdSearchFile func_00398B90
PS2_UNCONFIRMED int sceCdSearchFile(void* a0, const char* a1);
#define sceCdSync func_00398DA0
PS2_UNCONFIRMED int sceCdSync(int mode);
PS2_UNCONFIRMED int func_00399008(int a0);
PS2_UNCONFIRMED int sceCdDiskReady(int mode);
PS2_UNCONFIRMED int sceCdRead(unsigned int lbn, unsigned int sectors, void* buf, void* mode);
PS2_UNCONFIRMED int func_003999A8(void);
PS2_UNCONFIRMED int func_00399BD8(int media);
PS2_UNCONFIRMED int sceCdReadClock(void* rtc);
PS2_UNCONFIRMED int sceFsReset(void);
#define sceOpen func_003B4220
PS2_UNCONFIRMED int sceOpen(const char* name, int flags, ...);
#define sceWrite func_003B4AD8
PS2_UNCONFIRMED int sceWrite(int fd, const void* buf, int size);

PS2_END_DECLS

#endif
