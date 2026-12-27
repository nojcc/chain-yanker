/* The parts of the game that its code in the port calls but the port doesn't have yet. Each function logs its first
 * call and does nothing. docs/left-out.md lists all of them. This declares the ones that the port's own code calls. */
#ifndef GAME_OUTSIDE_H
#define GAME_OUTSIDE_H

/* A method of the player's camera */
void cCamera_stepState(void* camera);

#endif
