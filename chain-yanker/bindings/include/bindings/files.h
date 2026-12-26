#ifndef BINDINGS_FILES_H
#define BINDINGS_FILES_H

#include "bindings/stand_in.h"

PS2_BEGIN_DECLS

#define sceCdSearchFile func_00398B90
PS2_UNCONFIRMED int sceCdSearchFile(void* a0, const char* a1);
PS2_UNCONFIRMED int sceCdSync(int mode);
PS2_UNCONFIRMED int sceCdInit(int a0);
PS2_UNCONFIRMED int sceCdDiskReady(int mode);
PS2_UNCONFIRMED int sceCdRead(unsigned int lbn, unsigned int sectors, void* buf, void* mode);
PS2_UNCONFIRMED int func_003999A8(void);
PS2_UNCONFIRMED int sceCdMmode(int media);
PS2_UNCONFIRMED int sceCdReadClock(void* rtc);
PS2_UNCONFIRMED int sceFsReset(void);
PS2_UNCONFIRMED int sceOpen(const char* name, int flags, ...);
PS2_UNCONFIRMED int sceWrite(int fd, const void* buf, int size);

PS2_END_DECLS

#endif
