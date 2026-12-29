/* The parts of Capcom's sound driver on the main processor that the port can't take from the
 * decompilation: those that talk to the second processor, and those that also do something the port
 * doesn't have. That's sequences, sounds that are streamed from the disc, effects that CRI's
 * library plays, and reverb. */
#include "bindings/sde.h"

#include <stddef.h>

#include "bindings/cri.h"
#include "bindings/sde_internal.h"
#include "godhand/sndBank.h"
#include "godhand/sndTiming.h"
#include "ps2/libc.h"

/* The driver's state, besides what its headers declare */
extern void* D_00773250[SOUND_BANK_NUM];

int StoreSoundEntry_3749D8(short a0, void* a1) {
    STAND_IN(StoreSoundEntry_3749D8, ARG(a0), ARG(a1));
    return -1;
}

void SdeSsqHedOpen(short bank, void* hdr, int sysMem, int size) {
    STAND_IN(SdeSsqHedOpen, ARG(bank), ARG(hdr), ARG(sysMem), ARG(size));
}

_Static_assert(sizeof(SoundVoiceOrder) == sizeof(SndVoiceOut) &&
                   offsetof(SoundVoiceOrder, kind) == offsetof(SndVoiceOut, b3) &&
                   offsetof(SoundVoiceOrder, owner) == offsetof(SndVoiceOut, w4) &&
                   offsetof(SoundVoiceOrder, bank) == offsetof(SndVoiceOut, hC) &&
                   offsetof(SoundVoiceOrder, sample) == offsetof(SndVoiceOut, h10) &&
                   offsetof(SoundVoiceOrder, pitch) == offsetof(SndVoiceOut, h18) &&
                   offsetof(SoundVoiceOrder, left) == offsetof(SndVoiceOut, h1A) &&
                   offsetof(SoundVoiceOrder, right) == offsetof(SndVoiceOut, h1C),
               "The driver reads the game's orders as they are");

/* Finds the driver on the second processor. */
void SdeRpcClientInit(void) {
}

/* Sends a command to it. */
int func_003758E8(int command) {
    if (command == 0) {
        SoundDriver_Reset();
    } else if (command == 2) {
        SoundDriver_Run((const SoundVoiceOrder*)D_0076A9C0, D_0076B1C0);
    } else if (command == 3) {
        SoundDriver_SetBank(D_0076A880.bank, D_0076A880.sysMem, D_0076A880.size);
    }
    return 0;
}

/* Sends the orders. The PS2's version also measures how long that takes. */
void func_00375500(void) {
    func_003758E8(2);
}

/* 0 is mono, 1 stereo and 2 surround. */
int SdeSystemOutModeGet(void) {
    return D_0076A790.unk14;
}

void SdeSystemOutModeSet(int mode) {
    ADXT_SetOutputMono(mode == 0);
    D_0076A790.unk14 = mode;
}
