#ifndef BINDINGS_PAD_H
#define BINDINGS_PAD_H

#include "bindings/stand_in.h"

PS2_BEGIN_DECLS

int scePadInit(int mode);
int scePadPortOpen(int port, int slot, void* data);
int func_00397D20(int port, int slot, unsigned char* data);
int scePadGetState(int port, int slot);
int scePadGetReqState(int port, int slot);
int scePadInfoMode(int port, int slot, int term, int offs);
int scePadSetMainMode(int port, int slot, int offs, int lock);
int scePadSetActDirect(int port, int slot, const unsigned char* data);
int scePadSetActAlign(int port, int slot, const unsigned char* align);
int scePadInfoPressMode(int port, int slot);
int scePadEnterPressMode(int port, int slot);

PS2_END_DECLS

#endif
