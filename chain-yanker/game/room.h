/* The game's rooms. The game is always in one, with its own files, and the title screen is one of them. */
#ifndef GAME_ROOM_H
#define GAME_ROOM_H

#ifdef __cplusplus
extern "C" {
#endif

#include "godhand/cGame.h"
#include "godhand/cRoomSave.h"

enum { ROOM_COUNT = 112, NO_ROOM = 0xFFFF }; /* the most that there's space for */

/* The number of the title screen */
enum { ROOM_TITLE = 0x20 };

/* What the game does in a frame, cGame's state. */
enum { GAME_NEW, GAME_LOAD, GAME_CLEAR_STAGE, GAME_ENTER_ROOM, GAME_RUN_ROOM, GAME_LEAVE_ROOM };

#ifdef __cplusplus
}
#endif

#endif
