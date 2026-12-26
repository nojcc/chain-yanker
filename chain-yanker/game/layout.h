/* The game's layouts: sets of pictures that move, turn, grow and change colour. A file
 * has layouts and the textures they use (see docs/images.md). cIDBase shows one. */
#ifndef GAME_LAYOUT_H
#define GAME_LAYOUT_H

#include "godhand/cIDBase.h"
#include "godhand/cIDManager.h"
#include "godhand/cScrSpriteDraw.h"

cIDBaseObj* cIDBase(cIDBaseObj* self); /* the constructor */
void cIDBase_setDispFamily(cIDBaseObj* self, int id, int show);
void cIDBase_trans(cIDBaseObj* self);
int cIDBase_release(cIDBaseObj* self);

/* These are the angles' sine and cosine. */
float capVu0Sin(float angle);
float capVu0Cos(float angle);

#endif
