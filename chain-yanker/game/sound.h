/* The game's sound: the sound manager (cSnd), and the sound layer that it plays music
 * through. The decompilation's files declare many of these functions with an
 * int in place of a pointer, so the build's copies include this header instead.
 *
 * A node of music starts with a block that the sound layer reads by offset. See
 * godhand/cSnd.h and godhand/sndStream.h in ps2/include/replacements. */
#ifndef GAME_SOUND_H
#define GAME_SOUND_H

#include "bindings/music.h"
#include "bindings/sde.h"
#include "bindings/sif.h"
#include "bindings/sound_layer.h"
#include "godhand/cBgmData.h"
#include "godhand/cSnd.h"

struct SndStream;

/* The sound manager */
void func_002C9D20(cSnd* self); /* set it up */
void func_002C9F58(cSnd* self); /* the same without the volumes, for a restart */
void func_002CA040(cSnd* self); /* stop everything */
void cSnd_update(cSnd* self);
void cSnd_BgmEventSet(cSnd* self, int reqNo, int wordA, int wordB); /* load music, paused */
void cSnd_BgmEventFade(cSnd* self, int reqNo, float time, float level, float weight);
void cSnd_BgmEventStop(cSnd* self, int keep);
int cSnd_GetBgmAttr(cSnd* self);
void cSnd_resetAll(cSnd* self);

/* A table of music, which says how to play each piece */
cBgmData* cSnd_GetBgmData(cSnd* self, int index);
void cBgmData_Reset(cBgmData* data);
void cBgmData_UpdateLoad(cBgmData* data);
int cBgmData_LoadNumbered(cBgmData* data, int kind, int req);
int cBgmData_PrepareDecode(cBgmData* data);
int cBgmData_IsEmpty(cBgmData* data);
int cBgmData_IsReady(cBgmData* data);
int cBgmData_IsReadDone(cBgmData* data);
int cBgmData_HasLoadBits(cBgmData* data, int mask);
int cBgmData_AddLoadBits(cBgmData* data, int bits);
cBgmHead* cBgmData_GetHeadPtr(cBgmData* data);

/* A bank of sound effects. loadBits is 0x7F when all of it is loaded. */
cSeData* cSnd_GetSeData(cSnd* self, int bank);
int cSnd_SeLoadFile(cSnd* self, int bank, char* name); /* start to load it */
int cSnd_SeLoadNo(cSnd* self, int bank, int number);   /* the same by its kind's name and number */
int cSnd_SeIsLoaded(cSnd* self, int bank);             /* also 1 if it can't be loaded */
void func_002CABE8(cSnd* self); /* load the bank for the room in the game work, and wait for it */
int cSeData_LoadFile(cSeData* d, int bankId, const char* name);
int cSeData_LoadNumbered(cSeData* d, int bankId, int number);
void cSeData_MakeFileName(cSeData* d, int bankId, int number, char* name);
void cSeData_SelectHeap(cSeData* d);
void cSeData_Update(cSeData* d);
void cSeData_Release(cSeData* d);
int cSeData_PrepareDecode(cSeData* d);
int cSeData_CheckImage(cSeData* d);
int cSeData_ResolveBank(cSeData* d);
int cSeData_AllocSysMem(cSeData* d);
void cSeData_RegisterBank(cSeData* d);
int cSeData_HasBankKeys(cSeData* d);
int cSeData_IsAlive(cSeData* d);
int cSeData_IsFailed(cSeData* d);
int cSeData_IsReadDone(cSeData* d);
int cSeData_IsBankIdle(cSeData* d);
void cSeData_SetFailed(cSeData* d);
int cSeData_HasLoadBits(cSeData* d, unsigned int mask);
void cSeData_AddLoadBits(cSeData* d, int bits);
int cSeData_HeapAlloc(cSeData* d, int size);
void cSeData_HeapFree(cSeData* d, int address);

/* What copies a bank to the I/O processor and the sound processor. The port does that at
 * once, so the queue is only passed on. They return 0 if there's no such place. */
extern char D_00603A40[1];
int cSif_allocAndForward(void* queue, int from, int* to, int size);
int Forward2D2F78_2D3020(void* queue, int from, int to, int size); /* to the I/O processor's memory */
int func_002D30E0(void* queue, int from, int to, int size);        /* to the sound processor's */
int BankTable_isKeyFree(void* queue, int id);                      /* whether a copy is done */

/* The sound processor's memory: the first is for banks that stay loaded, the second for a
 * room's, and the third is a part of the second, for its enemies. */
extern cSndMemHeap D_00602F80, D_00603310, D_006036A0;
void cSndMemHeap_OpenMain(void);
void cSndMemHeap_OpenRoot(cSndMemHeap* heap, int start, int size);
void cSndMemHeap_OpenSub(cSndMemHeap* heap, cSndMemHeap* parent, int size);
void cSndMemHeap_ResetFirstBlk(cSndMemHeap* heap);
int cSndMemHeap_Alloc(cSndMemHeap* heap, int size); /* 0 if there's no room */
void cSndMemHeap_Free(cSndMemHeap* heap, int address);
void cSndMemHeap_Close(cSndMemHeap* heap);
cSndMemBlk* cSndMemHeap_FindFitBlk(cSndMemHeap* heap, unsigned int size);
cSndMemBlk* cSndMemHeap_FindUnusedBlk(cSndMemHeap* heap);

/* Effects. cSnd_SeCall_2CB8A0 (godhand/cSnd.h) plays one, and cSnd_SeFadeOut stops it. */
int cSnd_SeFadeOut(cSnd* self, int id, short frames);
cSndSeVoice* cSnd_GetVoice(cSnd* self, int index);
void cSnd_SeVoiceCallAll(cSnd* self, int bank,
                         int mode); /* forget a bank's; in mode 1 only those that haven't started */
void cSndSeVoice_Init(cSndSeVoice* voice);
int cSndSeVoice_IsActive(cSndSeVoice* voice);
void cSndSeVoice_Release(cSndSeVoice* voice, short bank, int mode);
void cSndSeVoice_Unlink(cSndSeVoice* voice);
void cSndSeVoice_Link(cSndSeVoice* voice);
void cSndSeVoice_Update(cSndSeVoice* voice);
int cSndSeVoice_Play(cSndSeVoice* voice, SndEntryParam* effect);
int func_002CEA00(cSndSeVoice* voice, SndEntryParam* effect); /* make it follow what it depends on */
void cSndSeVoice_Stop(cSndSeVoice* voice);
int cSndSeVoice_StartAtOrigin(cSndSeVoice* voice, short bank, short number, short volume, short pan, int flags,
                              int delay);
cSndSeVoice* cSnd_AllocVoice(cSnd* self);
void cSnd_flushPendingSe(cSnd* self); /* step them all */

/* Gives an effect its number, its flags and a sound ID, and puts it in the list of those that
 * play. Returns the ID, or 0 if it isn't to be played now. */
int cSndSeVoice_Setup(cSndSeVoice* voice, short bank, short number, int flags, int delay);

/* Gets the effect's entry from its bank. Returns -1 if there's none. */
int cSnd_SeCheckParam(void* voice, short bank, short number, void* effect);
short func_002CF258(void* voice, short* effect); /* the entry's volume */
short func_002CF298(short* voice);               /* the volume that it plays at */

/* What was played last. func_002CBD10 returns 1 if the effect is among it, unless count others
 * from first to last have been played since. object is 0 for any. */
void cSnd_SeRecentPush(cSnd* self, int bank, int number, int object);
int func_002CBD10(void* self, short bank, short number, int object, short first, short last, int count);

/* Finds the same effect among those that play. In mode 2 it's one that began no more than this
 * many frames ago. */
void* func_002CBF78(void* self, void* except, short bank, short number, int mode, int frames);

/* A node: one piece that plays or is ready to */
cSndBgmNode* func_002D2DB0(cSnd* self, int index);
cSndBgmNode* cSnd_FindBgmNode(cSnd* self, int bank, int reqNo);
cSndBgmNode* cSnd_AllocBgmNode(cSnd* self);
int cSnd_BgmNodeSet(cSndBgmNode* node, int bank, int reqNo, int state, int param, int wordA, int wordB);
int cSnd_BgmNodeStart(cSndBgmNode* node, int bank, int reqNo, int state, unsigned int param, int wordA, int wordB);
void cSndBgmNode_Init(cSndBgmNode* node);
int cSndBgmNode_Setup(cSndBgmNode* node, int bank, cSndBgmReq* req, int flags);
int cSndBgmNode_IsActive(cSndBgmNode* node);
void cSndBgmNode_StepState(cSndBgmNode* node);
int cSndBgmNode_Start(cSndBgmNode* node);
void cSndBgmNode_Run(cSndBgmNode* node);
void cSndBgmNode_Update(cSndBgmNode* node);
void cSndBgmNode_Resume(cSndBgmNode* node);
void cSndBgmNode_Release(cSndBgmNode* node);
void cSndBgmNode_FadeIn(cSndBgmNode* node, float time);
void cSndBgmNode_FadeOut(cSndBgmNode* node, float time);
void cSndBgmNode_FadeTo(cSndBgmNode* node, float to, float time);
void cSndBgmNode_Link(cSndBgmNode* node);
void cSndBgmNode_Unlink(cSndBgmNode* node);

/* The sound layer. bindings/sound_layer.h has the rest of it. */
int func_00373B20(void* self); /* whether it has several tracks */
int func_00373BA8(struct SndStream* stream, int freq, int nblk, int mode, int flag);
int func_00373D90(void* self, int partition, void* entry, int memory, int flag);
int func_00373F38(void* self, int partition, void* entry, int memory, int flag);
void FreeSequenceNode_373D48(int* self);
void func_00373F78(int* self);
void func_00373FA0(int* self);
void func_00373FC8(int* self);
void func_00373FF0(char* self, int kind, float volume);
void func_003740C8(char* self, float to, float time);
int func_00374170(int* self);
void func_003741B0(int* self, float scale);

/* What the port doesn't have, in game/outside.c: music with several tracks, music for a
 * place or a fight, and music in memory. */
void ClearSequenceNode_374318(void* self);
int func_00374360(void* self, int partition, void* entry);
int func_00374508(void* self, int partition, void* entry);
void func_00374548(void* self);
void func_00374570(void* self);
void func_00374598(void* self);
void func_003745C0(void* self, int kind, float volume, int track);
void func_00374720(void* self, float to, float time, int track);
int func_003748A8(void* self);
void cSndBgmNode_Fade(cSndBgmNode* node);
void func_002CCD80(cSndBgmNode* node);
void func_002D0EA0(cSnd* self);
int* cSnd_GetBgmLinkPtr(cSnd* self, int index);
int* cSnd_GetBgmEntryPtr(cSnd* self, int index);
void func_0032BDC0(int player, int memory, int file);

#endif
