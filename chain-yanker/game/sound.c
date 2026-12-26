/* The parts of the sound manager that the port can't take from the decompilation: functions
 * with no matching code, and those that also do something the port doesn't have. */
#include "game/sound.h"

#include "bindings/cri.h"
#include "bindings/graphics.h"
#include "bindings/sde.h"
#include "game/data.h"
#include "godhand/gameWork.h"

/* Bits of flagsAC */
enum { SND_BGM_EVENT = 0x10000000, SND_FIELD_BGM = 0x200000, SND_FIELD_BGM_OFF = 0x100000 };

/* The bit of flags5E4 that a menu over the game sets. */
enum { SYSFLAG_MENU = 0x8000000 };

void cScenario_sleepFrames(int frames);

/* Sets up the player for music. The PS2's version also gives CRI's library its memory and
 * threads, which the port's doesn't need. */
void func_002CA220(void) {
    func_0032BAF0(D_0044CE20);
    if (SdeSystemOutModeGet() == 0) {
        ADXT_SetOutputMono(1);
    }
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
    cSnd_updateLoads(self);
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
