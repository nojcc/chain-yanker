#include <stddef.h>

#include "game/decomp.h"
#include "godhand/gameWork.h"

GameWork D_007474A0;
void* Game_RoomJumpTable;

int* Game_Frame(void) {
    return &D_007474A0.frame;
}

int* Game_FrameShift(void) {
    return &D_007474A0.frameShift;
}

int* Game_Language(void) {
    return &D_007474A0.language;
}

int* Game_Flags(void) {
    return &D_007474A0.flags;
}

/* From 0x58C on. Only the fields before the first pointer, at 0x5AC, are where
 * GameSys has them. */
GameSys* Game_Sys(void) {
    return (GameSys*)&D_007474A0.pad588[4];
}

int* Game_DebugFlags(void) {
    return &D_007474A0.debugFlags;
}

unsigned short* Game_Room(void) {
    return &D_007474A0.room;
}

int* Game_Flags5D8(void) {
    return &D_007474A0.flags5D8;
}

int* Game_Flags5E4(void) {
    return &D_007474A0.flags5E4;
}

void* Game_DisplayBuffers(void) {
    return &D_007474A0.pad218[8];
}

int Game_IsPal(void) {
    return GameWork_isPal();
}
