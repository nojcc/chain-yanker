/* What the PS2 has on its I/O processor for sound: memory of its own, and a driver that
 * plays samples on the sound processor's voices.
 *
 * An address in the I/O processor's memory is only good for these functions. The main
 * processor has that memory somewhere else, which Iop_Memory returns. */
#ifndef BINDINGS_SOUND_DRIVER_H
#define BINDINGS_SOUND_DRIVER_H

#include "bindings/stand_in.h"

PS2_BEGIN_DECLS

struct SndVoiceOut;

/* The I/O processor's memory. Iop_Memory returns NULL if a part of the range doesn't exist. */
unsigned int Iop_Allocate(unsigned int size); /* 0 if there's no room */
int Iop_Free(unsigned int address);           /* 0, or -1 if nothing starts there */
void* Iop_Memory(unsigned int address, unsigned int size);

/* Copies samples to the sound processor's memory. Returns 0 if they don't fit there. */
int SoundMemory_Write(int address, const void* data, int size);

enum { SOUND_VOICE_NUM = 48, SOUND_BANK_NUM = 48 };

/* What the driver answers for each voice. */
typedef struct SoundVoiceStatus {
    unsigned short flags;
    unsigned short pad02;
    int owner;
} SoundVoiceStatus;

/* Stops every voice and forgets every bank. */
void SoundDriver_Reset(void);

/* Tells the driver where a bank is: the table of its samples in the I/O processor's memory,
 * and the samples in the sound processor's. */
void SoundDriver_SetBank(int bank, unsigned int table, int samples);

/* Follows the orders, one for each voice, and then writes how each voice is. */
void SoundDriver_Run(const struct SndVoiceOut* orders, SoundVoiceStatus* status);

PS2_END_DECLS

#endif
