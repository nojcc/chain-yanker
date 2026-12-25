/* The parts of the sound manager that the port can't take from the decompilation: functions
 * with no matching code, and those that find things by their size on the PS2 or also do
 * something the port doesn't have. */
#include "game/sound.h"

#include <stddef.h>
#include <string.h>

#include "bindings/graphics.h"
#include "bindings/sde.h"
#include "game/data.h"
#include "game/decomp.h"
#include "godhand/gameWork.h"

enum { BGM_DATA_NUM = 2 };

/* Bits of flagsAC */
enum { SND_BGM_EVENT = 0x10000000, SND_FIELD_BGM = 0x200000, SND_FIELD_BGM_OFF = 0x100000 };

/* The bit of flags5E4 that a menu over the game sets. */
enum { SYSFLAG_MENU = 0x8000000 };

cSnd D_005FEE00;

void cScenario_sleepFrames(int frames);

/* These give a table or a node by its number. */
cBgmData* cSnd_GetBgmData(cSnd* self, int index) {
    return self->unk40 + index;
}

cSndBgmNode* func_002D2DB0(cSnd* self, int index) {
    return self->bgmPool + index;
}

cSndBgmNode* cSnd_FindBgmNode(cSnd* self, int bank, int reqNo) {
    cSndBgmNode* node;
    for (node = self->bgmHead; node != NULL; node = node->next) {
        if (node->bank - 0x80 == bank && node->reqNo == reqNo) {
            return node;
        }
    }
    return NULL;
}

/* Sets up the player for music. The PS2's version also gives CRI's library its memory and
 * threads, which the port's doesn't need. */
static void SetUpPlayer(void) {
    func_0032BAF0(D_0044CE20);
    if (SdeSystemOutModeGet() == 0) {
        ADXT_SetOutputMono(1);
    }
}

/* Leaves out the first group of reverb. */
void func_002C9F58(cSnd* self) {
    const unsigned int attributes = 0x80000000;
    int i;
    self->f44 = 0;
    self->voicePool = self->voice;
    self->bgmPool = self->node;
    self->seEntry = self->seTable;
    cSndMemHeap_OpenMain();
    self->unk40 = (cBgmData*)(void*)self->bgmData;
    /* the three at 0x50, 0x58 and 0x5C on the PS2: which music may play */
    memcpy(&self->unk4C[4], &attributes, sizeof(attributes));
    memcpy(&self->unk4C[0xC], &attributes, sizeof(attributes));
    memcpy(&self->unk4C[0x10], &attributes, sizeof(attributes));
    self->f128 = -2;
    memset(&self->listenPos, 0, sizeof(self->listenPos));
    self->listenPos.w = 1.0f;
    memset(self->listenMtx, 0, sizeof(self->listenMtx));
    for (i = 0; i < 4; i++) {
        self->listenMtx[i * 5] = 1.0f;
    }
    self->listenMode = 0;
    for (i = 0; i < CSND_SE_RECENT_NUM; i++) {
        self->recent[i].a = -1;
        self->recent[i].b = -1;
        self->recent[i].tick = 0;
    }
    self->recentPos = 0;
    SetUpPlayer();
}

/* The PS2 has started its sound driver by now, as part of its modules. */
void func_002C9D20(cSnd* self) {
    sndDrv_start();
    func_002C9E78(self);
    func_002C9F58(self);
}

/* Stops everything and frees what's loaded. The original waits for as long as an effect
 * plays, which is forever if the sound doesn't play. On the PS2 this also stops CRI's
 * library. */
void func_002CA040(cSnd* self) {
    const int maximum = 10;
    cSndSeVoice* voice;
    cSndSeVoice* next;
    cSndBgmNode* node;
    int i;
    for (node = self->bgmHead; node != NULL; node = node->next) {
        cSndBgmNode_Release(node);
    }
    self->flagsAC = 0;
    self->flagsB0 = 0;
    for (voice = self->voiceHead; voice != NULL; voice = next) {
        next = voice->next;
        cSndSeVoice_Stop(voice);
    }
    func_00375050(0, 0);
    for (i = 0; i < maximum && SdeIssEndCheck() == 1; i++) {
        cSnd_update(self);
        sceGsSyncV(0);
    }
    cSnd_resetAll(self);
    cSndMemHeap_Close(&D_006036A0);
    cSndMemHeap_Close(&D_00603310);
    cSndMemHeap_Close(&D_00602F80);
}

static void StepTo(float* value, float target) {
    const float step = 0.1f;
    if (*value > target) {
        *value -= step;
        *value = *value < target ? target : *value;
    } else if (*value < target) {
        *value += step;
        *value = *value > target ? target : *value;
    }
}

/* Makes kinds of sound quieter while there's a menu over the game: f64 is for some effects,
 * f68 for those of objects, and f6C for music. The menus that leave the music as loud as it
 * was aren't in the port. The PS2's version has a fourth and a fifth, for other effects. */
static void StepVolumes(cSnd* self) {
    const float quiet = 0.45f;
    const int isMenu = (D_007474A0.flags5E4 & SYSFLAG_MENU) != 0;
    StepTo(&self->f64, isMenu ? 0.0f : 1.0f);
    StepTo(&self->f68, isMenu ? quiet : 1.0f);
    StepTo(&self->f6C, isMenu ? quiet : 1.0f);
}

/* cSnd_BgmControl: steps every node. */
static void StepMusic(cSnd* self) {
    const int isEvent = SYSFLAG_EVENT_RUNNING | SYSFLAG_SOFT_EVENT4;
    cSndBgmNode* node;
    for (node = self->bgmHead; node != NULL; node = node->next) {
        cSndBgmNode_StepState(node);
    }
    if (self->flagsAC & SND_BGM_EVENT) {
        for (node = self->bgmHead; node != NULL && node->state != 5; node = node->next) {
        }
        if (node == NULL) {
            cSnd_BgmEventStop(self, 0);
        }
    }
    if (D_007474A0.flags5E4 & isEvent) {
        for (node = self->bgmHead; node != NULL; node = node->next) {
            if (node->state2 != 2 && node->started60 != 0 && !func_00373A78(node)) {
                cSndBgmNode_FadeOut(node, 30.0f);
            }
        }
        self->f128 = -2;
        self->f138 = 3;
    } else if ((self->flagsAC & SND_FIELD_BGM) && !(self->flagsAC & SND_FIELD_BGM_OFF)) {
        func_002D0EA0(self);
    }
}

void cSnd_update(cSnd* self) {
    const short fade = 5;
    int i;
    StepVolumes(self);
    StepMusic(self);
    Forward33F690_325DD8(0);
    cSnd_flushPendingSe(self);
    func_00375380();
    func_00375500();
    for (i = 0; i < CSND_SE_ENTRY_NUM; i++) {
        cSeData_Update(cSnd_GetSeData(self, i));
    }
    for (i = 0; i < BGM_DATA_NUM; i++) {
        cBgmData_UpdateLoad(cSnd_GetBgmData(self, i));
    }
    for (i = 0; i < CSND_SE_STOP_NUM; i++) {
        cSnd_SeFadeOut(self, self->seStop[i], fade);
        self->seStop[i] = 0;
    }
}

static void LoadBank(cSnd* self, int bank, char* name) {
    cSeData_Release(cSnd_GetSeData(self, bank));
    cSnd_SeLoadFile(self, bank, name);
    while (!cSnd_SeIsLoaded(self, bank)) {
        cScenario_sleepFrames(1);
    }
}

/* Loads the two banks of effects that every room uses, and the table of the first music. If
 * the table can't be used, this goes on without music, where the original waits forever. */
void cSnd_LoadStartupBanks(cSnd* self) {
    cBgmData* data = cSnd_GetBgmData(self, 0);
    LoadBank(self, 0, D_0044CE28);
    LoadBank(self, 3, D_0044CE30);
    cBgmData_Reset(data);
    cBgmData_LoadNumbered(data, 0, 0);
    while (!cBgmData_IsEmpty(data) && !cBgmData_IsReady(data)) {
        cScenario_sleepFrames(1);
    }
}
