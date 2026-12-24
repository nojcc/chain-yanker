/* Corrects GAMEWORK_AT in the decompilation's godhand/gameWork.h, which puts an
 * address in an int, and keeps the rest of it. */
#ifndef PS2_REPLACEMENTS_GAMEWORK_H
#define PS2_REPLACEMENTS_GAMEWORK_H

#include_next "godhand/gameWork.h"

#undef GAMEWORK_AT
#define GAMEWORK_AT(field) (D_007474A0.field)

#endif
