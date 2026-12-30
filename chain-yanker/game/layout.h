/* The game's layouts: sets of pictures that move, turn, grow and change colour. A file
 * has layouts and the textures they use (see docs/images.md). cIDBase shows one. */
#ifndef GAME_LAYOUT_H
#define GAME_LAYOUT_H

#include "godhand/cIDBase.h"
#include "godhand/cIDManager.h"
#include "godhand/cScrSpriteDraw.h"
#include "godhand/capVu0.h"

cIDBaseObj* cIDBase(cIDBaseObj* self); /* the constructor */
void cIDBase_setDispFamily(cIDBaseObj* self, int id, int show);
int cIDBase_release(cIDBaseObj* self);

#endif
