/* Runs the game. */
#ifndef GAME_GAME_H
#define GAME_GAME_H

#ifdef __cplusplus
extern "C" {
#endif

/* Loads the game's data. Copy::OpenGame has to open the player's copy first. Returns 0, after logging why, if the data
 * isn't what the port expects. Game_run needs it. */
int Game_LoadData(void);

/* The game's own main function: it starts the game and runs its main loop, which never returns. Draw_OnPicture
 * (bindings/pictures.h) has a way to end the program. */
int Game_run(void);

/* Shows the debug text that the game prints, which the original never does. */
void Game_ShowDebugText(int isShown);

/* Ends every task. */
void Game_Stop(void);

#ifdef __cplusplus
}
#endif

#endif
