/* The parts of the sound manager that the decompilation has no matching C for. */
#include "game/sound.h"

#include "bindings/cri.h"
#include "godhand/gameWork.h"

/* Bits of flagsAC */
enum { SND_BGM_EVENT = 0x10000000, SND_FIELD_BGM = 0x200000, SND_FIELD_BGM_OFF = 0x100000 };

/* The bit of flags5E4 that a menu over the game sets. */
enum { SYSFLAG_MENU = 0x8000000 };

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
void func_002CAF28(cSnd* self) {
    const float quiet = 0.45f;
    const int isMenu = (D_007474A0.flags5E4 & SYSFLAG_MENU) != 0;
    StepTo(&self->f64, isMenu ? 0.0f : 1.0f);
    StepTo(&self->f68, isMenu ? quiet : 1.0f);
    StepTo(&self->f6C, isMenu ? quiet : 1.0f);
}

/* Steps every node of music. */
void cSnd_BgmControl(cSnd* self) {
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
