/* The player: Gene, and the pieces that hang at his waist. */
#ifndef GAME_PLAYER_H
#define GAME_PLAYER_H

/* The places in the player's method table that the port uses. */
enum { PLAYER_IS_HIDDEN = 6, PLAYER_START = 8, PLAYER_MOVE = 10 };
extern char D_0041D220[];

int func_00107F58(void* player);  /* makes his model. Returns 0 if it can't */
void func_00108AB0(void* player); /* goes on with him for a frame */
void func_0031C5C0(void);         /* puts him at the place where the room starts */

#endif
