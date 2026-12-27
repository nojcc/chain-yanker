/* Runs the game. */
#ifndef GAME_GAME_H
#define GAME_GAME_H

#ifdef __cplusplus
extern "C" {
#endif

/* Loads the game's data, and finds whether the port has every function that the game needs to start. Copy::OpenGame
 * has to open the player's copy first. Returns 0, after logging why, if the game can't start. */
int Game_CanStart(void);

/* Runs the game's main loop, which never returns. */
void Game_Run(void);

/* Shows the debug text that the game prints, which the original never does. */
void Game_ShowDebugText(int isShown);

/* Ends every task. */
void Game_Stop(void);

#ifdef __cplusplus
}
#endif

#endif
