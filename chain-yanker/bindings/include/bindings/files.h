#ifndef BINDINGS_FILES_H
#define BINDINGS_FILES_H

#include "bindings/stand_in.h"

PS2_BEGIN_DECLS

typedef struct sceCdRMode sceCdRMode;
typedef struct sceCdlFILE sceCdlFILE;

#define sceCdSearchFile func_00398B90
int sceCdSearchFile(sceCdlFILE* fp, const char* name);
PS2_UNCONFIRMED int sceCdSync(int mode);
int sceCdInit(int a0);
PS2_UNCONFIRMED int sceCdDiskReady(int mode);
int sceCdRead(unsigned int lbn, unsigned int sectors, void* buf, sceCdRMode* mode);
PS2_UNCONFIRMED int func_003999A8(void);
int sceCdMmode(int media);
PS2_UNCONFIRMED int sceCdReadClock(void* rtc);
int sceFsReset(void);
int sceOpen(const char* name, int flags, ...);
PS2_UNCONFIRMED int sceWrite(int fd, const void* buf, int size);

PS2_END_DECLS

#endif
