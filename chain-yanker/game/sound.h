/* The game's sound, as far as music goes: the sound manager (cSnd), and the sound layer that
 * it plays music through. The decompilation's files declare many of these functions with an
 * int in place of a pointer, so the build's copies include this header instead.
 *
 * A node of music starts with a block that the sound layer reads by offset. See
 * godhand/cSnd.h and godhand/sndStream.h in ps2/include/replacements. */
#ifndef GAME_SOUND_H
#define GAME_SOUND_H

#include "bindings/music.h"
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
