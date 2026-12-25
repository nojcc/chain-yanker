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

/* Plays another of the game's movies at the start: a number from docs/movies.md, where 1 is the
 * one that belongs there. Call it before Game_Start. */
enum { GAME_MOVIE_COUNT = 6 };
void Game_ChooseMovie(int number);

/* Fades the screen to black and back, over and over, on a coloured background. */
void Game_RepeatFades(int repeats);

/* Ends every task. */
void Game_Stop(void);

#ifdef __cplusplus
}
#endif

#endif
