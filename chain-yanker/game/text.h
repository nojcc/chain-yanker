/* The game's debug text. */
#ifndef GAME_TEXT_H
#define GAME_TEXT_H

#ifdef __cplusplus
extern "C" {
#endif

/* Copies the font that FileBuf_init loaded to video memory. The original has the
 * code to draw text but none that does this. */
void Game_LoadFont(void);

/* Lets the next frame print, which has a limit on how many characters it draws. The
 * original never does this either. */
void Game_ResetText(void);

/* Prints at x and y on the screen, in one of 8 colours. The group chooses which text
 * is shown. */
void printf_2E0DA8(int x, int y, int color, int group, const char* format, ...);

/* Shows figures about the textures, and clears them for the next frame. */
void func_00150AA8(char* textures);

/* What manages the textures. The port only has its figures. */
enum { TEXTURE_MANAGER_SIZE = 0x3F8B0 };
extern char D_004664A0[TEXTURE_MANAGER_SIZE];

#ifdef __cplusplus
}
#endif

#endif
