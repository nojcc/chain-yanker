/* The parts of the layout code that the decompilation has no C for, and its variables. */
#include "game/layout.h"

#include <math.h>
#include <stddef.h>
#include <string.h>

#include "game/data.h"
#include "game/decomp.h"
#include "game/draw.h"
#include "godhand/cIDBaseAnim.h"
#include "godhand/drawPrim.h"

/* Bits of the flags of an entry, and of the record in the file that it comes from. */
enum { ENTRY_CELLS_ENDED = 0x4000, ENTRY_PAUSED = 0x20, RECORD_LOOPS_CELLS = 0x100000, RECORD_HAS_CELLS = 0x2000000 };

_Static_assert(sizeof(cIDBaseEnt) == CIDMGR_BUF_SIZE, "a buffer is one entry");

/* A path has at most this many points in a record. */
enum { MAX_POINTS = 16 };

/* The system's own manager, and the word that says which one is in use. */
static cIDManager sManager;
static cIDManager* sCurrentManager;
cIDManager* D_003C2388 = &sManager;
cIDManager** D_003C2384 = &sCurrentManager;

/* What asking for an entry that isn't there gives. */
cIDBaseEnt D_005CB300;

float ESLib_ESCatMullRom(float t, float p0, float p1, float p2, float p3);

#pragma STDC FP_CONTRACT OFF

/* The original works these out with a polynomial, for angles up to a half turn either
 * way. This uses the C library. */
float capVu0Sin(float angle) {
    return sinf(angle);
}

float capVu0Cos(float angle) {
    return cosf(angle);
}

cIDBaseEnt* cIDBase_getIDWork(cIDBaseObj* self, int id) {
    int i;
    if (self->ent != NULL) {
        for (i = 0; i < self->entNum; i++) {
            if (((unsigned int)self->ent[i].flags & IDENT_FLAG_ACTIVE) && self->ent[i].id == id) {
                return &self->ent[i];
            }
        }
    }
    return &D_005CB300;
}

int func_002ACF30(cIDManager* self, void* buf, int tag, int arg) {
    cIDJob* job;
    (void)arg;
    if (self->poolUsed == 0 || self->jobNum == 0) {
        return 0;
    }
    job = &self->job[self->jobNum - 1];
    if (job->tag != tag || self->pool + (self->poolUsed - job->bufNum) * CIDMGR_BUF_SIZE != buf) {
        return 0;
    }
    self->jobNum--;
    self->poolUsed -= job->bufNum;
    return 1;
}

/* Shows the parts of a texture one after the other. */
void func_002ABDC0(cIDBaseObj* self, cIDBaseEnt* ent) {
    const cIDBaseSrcAnim* src = (const cIDBaseSrcAnim*)ent->src;
    const int rate = src->uvRate, columns = src->uvCols, rows = src->uvRows;
    const int total = columns * rows;
    const int frame = ent->jit[0];
    if (!(src->flags & RECORD_HAS_CELLS) || (ent->flags & ENTRY_CELLS_ENDED) || src->uvStop != 0 || rate == 0 ||
        total == 0) {
        return;
    }
    if (frame % rate == 0) {
        const int step = frame / rate % (total * total);
        const int back = step < total ? step : (total - 1) * 2 - frame;
        const int isBackAndForth = src->uvMode & 1;
        int cell = 0, column, row;
        self->b1D = 0;
        switch (src->uvMode) {
        case 0:
            cell = step;
            break;
        case 1:
            cell = back;
            break;
        case 2:
            cell = total - (step + 1);
            break;
        case 3:
            cell = total - (back + 1);
            break;
        }
        column = cell % columns;
        row = cell / columns % rows;
        ent->f70[0] = (float)column / (float)columns;
        ent->f70[1] = (float)row / (float)rows;
        ent->f70[2] = (float)(column + 1) / (float)columns;
        ent->f70[3] = (float)(row + 1) / (float)rows;
        if (src->uvMode < 4 && step >= (isBackAndForth ? total * 2 - 1 : total)) {
            cIDBaseEnt_setFlag(ent, ENTRY_CELLS_ENDED, !(src->flags & RECORD_LOOPS_CELLS));
        }
    }
    if (!(ent->flags & ENTRY_PAUSED)) {
        ent->jit[0]++;
    }
}

/* Finds the place on an entry's path that is this part of its length from the start. The
 * first and the last point only shape its ends, so it goes from the second to the last
 * but one. Gives the point before that place and how far on it is to the next one, or
 * returns NULL if there is no such place. */
static const float (*FindOnPath(const cIDBaseEnt* ent, float t, float* part))[2] {
    const float (*points)[2] = ent->part[0];
    const float target = t * *(const float*)ent->unk9C;
    float length = 0.0f;
    short count;
    int i;
    memcpy(&count, &ent->src->unk67[7], sizeof(count));
    if (1.0f < t || count < 4 || count > MAX_POINTS) {
        return NULL;
    }
    for (i = 1;; i++) {
        const float dx = points[i][0] - points[i + 1][0], dy = points[i][1] - points[i + 1][1];
        const float distance = sqrtf(dx * dx + dy * dy);
        if (target < length + distance || i == count - 3) {
            const float beyond = target - length;
            *part = distance == 0.0f ? 0.0f : beyond < distance ? beyond / distance : 1.0f;
            return &points[i];
        }
        length += distance;
    }
}

/* Along a curve through the points */
int func_002AC6E0(cIDBaseObj* self, float t, float* x, float* y, cIDBaseEnt* ent) {
    float part;
    const float (*p)[2] = FindOnPath(ent, t, &part);
    (void)self;
    if (p == NULL) {
        return 0;
    }
    *x = ESLib_ESCatMullRom(part, p[-1][0], p[0][0], p[1][0], p[2][0]);
    *y = ESLib_ESCatMullRom(part, p[-1][1], p[0][1], p[1][1], p[2][1]);
    return 1;
}

/* Along straight lines between them */
int func_002AC878(cIDBaseObj* self, float t, float* x, float* y, cIDBaseEnt* ent) {
    float part;
    const float (*p)[2] = FindOnPath(ent, t, &part);
    (void)self;
    if (p == NULL) {
        return 0;
    }
    *x = p[0][0] + (p[1][0] - p[0][0]) * part;
    *y = p[0][1] + (p[1][1] - p[0][1]) * part;
    return 1;
}

static unsigned int Scale(unsigned int color, int shift, float scale) {
    const int part = (int)((float)(color >> shift & 0xFF) * scale);
    return part > 0 ? (unsigned int)part << shift : 0;
}

void* func_002C5EA8(cScrSpriteDraw* draw, void* tex, unsigned int color, int align, float x, float y, float w, float h,
                    float angle, float u0, float v0, float u1, float v1, float scale) {
    float right[2], down[2], start[2];
    cScrVtx corners[4];
    cScrTexCfg config;
    unsigned long long* packet;
    float c, s;
    int i;
    if (tex == NULL || align < ALIGN_MIDDLE || align > ALIGN_BOTTOM_RIGHT) {
        return NULL;
    }
    c = capVu0Cos(angle);
    s = capVu0Sin(angle);
    w *= draw->scaleX;
    h *= draw->scaleY;
    right[0] = w * c;
    right[1] = w * s;
    down[0] = -h * s;
    down[1] = h * c;
    start[0] = x + draw->shiftX;
    start[1] = y + draw->shiftY;
    for (i = 0; i < 2; i++) {
        if (align == ALIGN_MIDDLE) {
            start[i] -= (right[i] + down[i]) * 0.5f;
        }
        if (align == ALIGN_TOP_RIGHT || align == ALIGN_BOTTOM_RIGHT) {
            start[i] -= right[i];
        }
        if (align == ALIGN_BOTTOM_LEFT || align == ALIGN_BOTTOM_RIGHT) {
            start[i] -= down[i];
        }
    }
    for (i = 0; i < 4; i++) {
        const float across = (float)(i & 1), along = (float)(i >> 1);
        cScrVtx_set(&corners[i], start[0] + right[0] * across + down[0] * along,
                    start[1] + right[1] * across + down[1] * along, draw->clip);
        corners[i].x = corners[i].x * scale + D_003C1184 * (1.0f - scale) * 0.5f;
    }
    memset(&config, 0, sizeof(config));
    config.mode = SCR_TEX_RECT;
    config.u0 = u0;
    config.v0 = v0;
    config.u1 = u1;
    config.v1 = v1;
    color = Scale(color, 24, draw->alphaScale) | Scale(color, 16, draw->blueScale) | Scale(color, 8, draw->greenScale) |
            Scale(color, 0, draw->redScale);
    packet = Gp_draw_polyFT4(corners, color, 1, tex, D_003C11B0, LAYOUT_PALETTE, &config, draw->colorNo, draw->fontNo);
    if (packet != NULL) {
        packet[POLY_FT4_TEST] = SCR_PKT_TAG; /* ignore the depth of what's behind it */
    }
    return packet;
}

/* Queues an entry's picture. */
void cIDBase_transTex(cIDBaseObj* self, cIDBaseDraw* draw, cIDBaseEnt* ent) {
    void* tex = ent->tex;
    if (tex == NULL) {
        tex = cIDManager_getTexAddr(*D_003C2384, ent->b8A, ent->b8B + 1u);
    }
    draw->colorNo = self->mode == 6 ? ent->b8D : self->mode;
    draw->fontNo = ent->h8E;
    func_002C5EA8((cScrSpriteDraw*)draw, tex, ent->color.word, ent->b89, ent->drawX, ent->drawY,
                  ent->f68 * ent->drawSclX, ent->f6C * ent->drawSclY, ent->drawRot, ent->f70[0], ent->f70[1],
                  ent->f70[2], ent->f70[3], ent->f80);
}
