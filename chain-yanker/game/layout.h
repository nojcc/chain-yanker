/* The game's layouts: sets of pictures that move, turn, grow and change colour. A file
 * has layouts and the textures they use (see docs/images.md). cIDBase shows one. */
#ifndef GAME_LAYOUT_H
#define GAME_LAYOUT_H

#include "godhand/cIDBase.h"
#include "godhand/cIDManager.h"
#include "godhand/cScrSpriteDraw.h"

/* What of a rectangle is at the place it's drawn at. */
enum { ALIGN_MIDDLE, ALIGN_TOP_LEFT, ALIGN_TOP_RIGHT, ALIGN_BOTTOM_LEFT, ALIGN_BOTTOM_RIGHT };

/* Queues a rectangle with a texture, turned by an angle around the place. The texture's
 * part goes from (u0, v0) to (u1, v1), where 1 is its whole size. Returns the packet, or
 * NULL. */
void* func_002C5EA8(cScrSpriteDraw* draw, void* tex, unsigned int color, int align, float x, float y, float w, float h,
                    float angle, float u0, float v0, float u1, float v1, float scale);

cIDBaseObj* cIDBase(cIDBaseObj* self); /* the constructor */
void cIDBase_setDispFamily(cIDBaseObj* self, int id, int show);
void cIDBase_trans(cIDBaseObj* self);
int cIDBase_release(cIDBaseObj* self);

/* These are the angles' sine and cosine. */
float capVu0Sin(float angle);
float capVu0Cos(float angle);

#endif
