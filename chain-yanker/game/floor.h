/* The floor and the walls of a room. ChkLine, in godhand/cCollisionSolid.h, finds the first one between two places. */
#ifndef GAME_FLOOR_H
#define GAME_FLOOR_H

void func_0012E670(void* ground);           /* finds them in the room's file */
void InitZeroAndSetup_12E800(void* ground); /* forgets them when the room ends */

#endif
