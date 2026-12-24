/* Runs the game. */
#ifndef GAME_GAME_H
#define GAME_GAME_H

#ifdef __cplusplus
extern "C" {
#endif

/* Starts the game as the PS2 does, up to its first frame. Copy::OpenGame has to
 * open the player's copy first. Returns 0, after logging why, if it can't. */
int Game_Start(void);

/* Runs one pass of the game's main loop. It waits for as many vertical blanks as
 * the game asks for, which is 2 (30 frames a second) unless the game changes it. */
void Game_RunFrame(void);

/* Shows the debug text that the game prints, which the original never does. */
void Game_ShowDebugText(int isShown);

/* Fades the screen to black and back, over and over, on a coloured background. */
void Game_RepeatFades(int repeats);

/* Ends every task. */
void Game_Stop(void);

#ifdef __cplusplus
}
#endif

#endif
