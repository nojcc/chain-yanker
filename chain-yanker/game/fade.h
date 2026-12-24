/* The game's fades. */
#ifndef GAME_FADE_H
#define GAME_FADE_H

#ifdef __cplusplus
extern "C" {
#endif

#include "godhand/classFADE.h"

void func_00307388(classFADE* self); /* draw it, and go on to the next frame */

/* Goes on with what Game_RepeatFades asked for. */
void Game_StepFades(void);
int Game_AreFadesRepeating(void);

#ifdef __cplusplus
}
#endif

#endif
