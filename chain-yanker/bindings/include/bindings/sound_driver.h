/* The sound driver, which the PS2 runs on its I/O processor. It plays the samples of banks.
 *
 * To load a bank, the PS2 copies its table of samples to that processor's memory, and the samples
 * to the sound processor's. Here the driver takes both. The table goes by a number, and the samples
 * by the address that the game has chosen for them. */
#ifndef BINDINGS_SOUND_DRIVER_H
#define BINDINGS_SOUND_DRIVER_H

#include "bindings/stand_in.h"

PS2_BEGIN_DECLS

struct SndVoiceOut;

int SoundDriver_OpenTable(int size);                               /* its number, or 0 */
int SoundDriver_CloseTable(int table);                             /* 0, or -1 if there's no such table */
int SoundDriver_WriteTable(int table, const void* data, int size); /* 0 if it doesn't fit */
void SoundDriver_WriteSamples(int address, const void* data, int size);

enum { SOUND_VOICE_NUM = 48, SOUND_BANK_NUM = 48 };

/* What the driver answers for each voice. */
typedef struct SoundVoiceStatus {
    unsigned short flags;
    unsigned short pad02;
    int owner;
} SoundVoiceStatus;

/* Stops every voice and forgets every bank. */
void SoundDriver_Reset(void);

/* Decodes a bank's samples, and keeps only that. The game can set the same bank several times. */
void SoundDriver_SetBank(int bank, int table, int address);

/* Follows the orders, one for each voice, and then writes how each voice is. */
void SoundDriver_Run(const struct SndVoiceOut* orders, SoundVoiceStatus* status);

PS2_END_DECLS

#endif
