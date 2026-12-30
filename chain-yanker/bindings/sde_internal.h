/* The sound driver's functions that only the driver itself calls. The ones without a comment
 * are the decompilation's. */
#ifndef SDE_INTERNAL_H
#define SDE_INTERNAL_H

#include "bindings/sde.h"
#include "bindings/sound_driver.h"
#include "bindings/system.h"
#include "godhand/SndEntry.h"
#include "godhand/seqNode.h"

extern SoundVoiceStatus D_0076B1C0[SOUND_VOICE_NUM];

/* How loud an effect is at a distance, and its other value that depends on it. ref is the
 * effect's entry. Returns 0, 1 if the effect has no such curve, or -1 if it can't tell. */
int func_003781F8(short distance, const void* ref, unsigned short* out);
int func_00378398(short distance, const void* ref, unsigned short* out);

/* Gives the I/O processor a command: 2 for the orders, and 3 for a bank. */
int func_003758E8(int command);

int func_00378180(short angle, void* out);
void func_00386D48(void);
void func_00377ED0(void);
void func_0037C930(void);
void func_0037CA98(void);
void func_0037CAE0(void);
void SdeVoiceOrderMake(void);

#endif
