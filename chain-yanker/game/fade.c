/* classFADE, which fades the whole screen from one colour to another. The decompilation
 * has no C for it.
 *
 * It draws a rectangle in front of everything else, whose colour and opacity change with
 * each frame. An opacity of 0x80 already hides what's behind it. */
#include "game/fade.h"

#include "game/draw.h"
#include "game/game.h"
#include "godhand/cScrSpriteDraw.h"
#include "godhand/drawPrim.h"
#include "godhand/gameWork.h"
#include "godhand/gsPacket.h"
#include "ps2/libc.h"

/* Bits of `state`. The decompilation names one of them after its number: bit 2, which
 * is FADE_ENDED. */
enum {
    FADE_ACTIVE = 1,
    FADE_STAYS = 2, /* the last colour stays until something stops it */
    FADE_ENDED = 4,
    FADE_IN_FRONT = 8, /* ignores the depth of what's behind it */
    FADE_IN_FRONT_TOO = 0x10
};

/* The first word of the flags that hide things is flags5E0. This one hides fades. */
enum { HIDE_FADES = 14 };

/* From the middle to an edge, on a television of 640 by 480. */
#define FADE_WIDTH (640.0f * 2.0f)
#define FADE_HEIGHT 480.0f

/* The constructor, which does nothing. */
void func_003077B0(classFADE* self) {
    (void)self;
}

/* Whether a flag is set. The first one is the highest bit of the first word. */
static int IsFlagSet(const unsigned int* flags, unsigned int number) {
    return (flags[number / 32] & 0x80000000u >> number % 32) != 0;
}

void classFADE_start(classFADE* self, unsigned int kind, unsigned int state, unsigned int type, unsigned int col,
                     unsigned int col2, unsigned int time) {
    self->col = (int)col;
    self->col2 = (int)col2;
    self->kind = (unsigned char)kind;
    self->state = (unsigned char)(state | FADE_ACTIVE);
    self->time = (unsigned short)((time & 0xFFFF) << D_007474A0.frameShift);
    self->count = 0;
    self->x = (short)((GS_WINDOW_CENTER - D_003C1180 / 2) * 16);
    self->y = (short)(D_00586B80 * 16);
    self->w = 0x200 * 16;
    self->h = 0x1C0 * 16;
    if (type == 0) {
        self->tag = GS_SET_ALPHA(0, 1, 0, 1, 0x80); /* mix */
    } else if (type == 1) {
        self->tag = GS_SET_ALPHA(1, 2, 2, 0, 0x80); /* add */
    } else if (type == 2) {
        self->tag = GS_SET_ALPHA(1, 0, 2, 2, 0x80); /* take away */
    }
    classFADE_setOt(self, 7, 1);
}

void classFADE_kill(classFADE* self) {
    self->state = 0;
}

int classFADE_status(classFADE* self) {
    return self->state;
}

void classFADE_setOt(classFADE* self, int ot, int pri) {
    self->otMin = (unsigned int)ot;
    self->otMax = (unsigned int)pri;
}

void func_00307388(classFADE* self) {
    cScrTexCfg config;
    unsigned char from[4], to[4], now[4];
    unsigned int color;
    int i;
    if (IsFlagSet(&D_007474A0.flags5E0, HIDE_FADES) || !(self->state & FADE_ACTIVE)) {
        return;
    }
    memcpy(from, &self->col, sizeof(from));
    memcpy(to, &self->col2, sizeof(to));
    if (self->count == self->time) {
        if (self->state & FADE_STAYS) {
            self->state |= FADE_ENDED;
        } else {
            self->state = 0; /* this is the last frame it's drawn in */
        }
        memcpy(now, to, sizeof(now));
    } else {
        for (i = 0; i < 4; i++) {
            now[i] = (unsigned char)(from[i] + self->count * (to[i] - from[i]) / self->time);
        }
        self->count++;
    }
    memcpy(&color, now, sizeof(color));

    memset(&config, 0, sizeof(config));
    config.mode = SCR_TEX_TEST | TEX_BLEND;
    config.test = GS_SET_TEST(0, 0, 0, 0, 0, 0, 1,
                              self->state & (FADE_IN_FRONT | FADE_IN_FRONT_TOO) ? GS_ZTST_ALWAYS : 3 /* nearer */);
    TEX_BLEND_VALUE(&config) = (unsigned long long)self->tag;
    /* The original passes on the numbers from classFADE_start as they are. They're in sixteenths of a pixel, but the
     * next function takes pixels, so the rectangle ends up much larger than the screen. This one is as well, because a
     * wide picture has more on both sides. */
    func_0015C928((int)color, &config, (int)self->otMin, (int)self->otMax, 0, (float)D_003C1180 / 2.0f,
                  (float)D_003C118C / 2.0f, (float)(0xFFFF - self->kind), FADE_WIDTH, FADE_HEIGHT, 0.0f);
}

/* A way to look at the game's fades: this starts the ones it uses most, to black and
 * then back, in place of the title screen. */

enum { FADE_TIME = 15, PAUSE = 15 }; /* in frames */
static const unsigned int kBlack = 0xFF000000u, kClear = 0;
static const int kBackground = 0x905030;

static int sRepeats;
static int sIsBlack;
static int sFrame;

void Game_RepeatFades(int repeats) {
    sRepeats = repeats;
    sIsBlack = 0;
    sFrame = 0;
    if (!repeats) {
        classFADE_kill(&D_00747470);
    }
}

int Game_AreFadesRepeating(void) {
    return sRepeats;
}

void Game_StepFades(void) {
    if (!sRepeats) {
        return;
    }
    D_007474A0.bgColor = kBackground;
    if (++sFrame < FADE_TIME + PAUSE) {
        return;
    }
    sFrame = 0;
    classFADE_start(&D_00747470, 0, FADE_IN_FRONT | FADE_STAYS, 0, sIsBlack ? kBlack : kClear,
                    sIsBlack ? kClear : kBlack, FADE_TIME);
    sIsBlack = !sIsBlack;
}
