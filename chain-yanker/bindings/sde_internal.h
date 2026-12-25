/* The sound driver's functions that only the driver itself calls. The ones without a comment
 * are the decompilation's. */
#ifndef SDE_INTERNAL_H
#define SDE_INTERNAL_H

#include "bindings/sde.h"
#include "bindings/sound_driver.h"
#include "bindings/system.h"
#include "godhand/seqNode.h"

extern SoundVoiceStatus D_0076B1C0[SOUND_VOICE_NUM];

/* A random number from 0 to 255. */
int func_00377FA0(void);

/* Finds a place for an effect among the voices that it may use, where req is the effect's
 * entry. It takes a free one, or else ends the oldest of those with the lowest priority.
 * Returns NULL if they're all more important. */
char* SdeVmngOpenForIss(void* req);

/* How loud an effect is at a distance, and its other value that depends on it. ref is the
 * effect's entry. Returns 0, 1 if the effect has no such curve, or -1 if it can't tell. */
int func_003781F8(short distance, const void* ref, unsigned short* out);
int func_00378398(short distance, const void* ref, unsigned short* out);

/* Gives the I/O processor a command: 2 for the orders, and 3 for a bank. */
int func_003758E8(int command);

struct SeqCmd* SeqCmd_findStartByMask(unsigned char mask, int owner);
short SdeVregRndPchGet(SeqRange* range);
int func_00378180(short angle, void* out);
void InitSoundBlock_374D98(short a0, short a1, short* a2);
void func_00386D48(void);
void func_00377ED0(void);
void func_0037C930(void);
void func_0037CA98(void);
void func_0037CAE0(void);
void SdeVoiceOrderMake(void);
char* func_0037D170(void);
char* func_0037D220(unsigned char mask, short id);
void* func_0037D060(int id);
void* func_0037D100(unsigned short number);
char* SdeVmngOpenNml(void* req);
SeqNode* func_0037D310(signed char n);

#endif
