/* The game's debug text. */
#ifndef GAME_TEXT_H
#define GAME_TEXT_H

#ifdef __cplusplus
extern "C" {
#endif

#include "godhand/debugPrint.h"

/* Lets the next frame print, which has a limit on how many characters it draws. The
 * original never does this. */
void Game_ResetText(void);

/* Shows figures about the textures, and clears them for the next frame. */
void func_00150AA8(char* textures);

/* What manages the textures. The port only has its figures. */
enum { TEXTURE_MANAGER_SIZE = 0x3F8B0 };
extern char D_004664A0[TEXTURE_MANAGER_SIZE];

#ifdef __cplusplus
}
#endif

#endif
