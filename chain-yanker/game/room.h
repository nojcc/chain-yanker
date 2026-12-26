/* The game's rooms. The game is always in one, with its own files, and the title screen is one of them. */
#ifndef GAME_ROOM_H
#define GAME_ROOM_H

#ifdef __cplusplus
extern "C" {
#endif

#include "godhand/cGame.h"

/* A row of the game's table of rooms. In the original the three functions are in the room's module, which sets them
 * when it's loaded. Here they're the port's own, and func_002BE708 sets them. */
typedef struct RoomRecord {
    unsigned short room;     /* 0x00 0xFFFF after the last one */
    unsigned short savePage; /* 0x02 where it's remembered what happened in it, or 0xFFFF */
    void (*prepare)(void);   /* 0x04 called when its file is loaded */
    void (*start)(void);     /* 0x08 called when the rest is set up */
    void (*move)(void);      /* 0x0C called every frame */
    unsigned char hasModule; /* 0x10 */
    char unk11[3];
} RoomRecord; /* 0x14 */

enum { ROOM_COUNT = 112, NO_ROOM = 0xFFFF }; /* the most that there's space for */
extern RoomRecord D_003C26C0[ROOM_COUNT];

/* The number of the title screen */
enum { ROOM_TITLE = 0x20 };

/* What the game does in a frame, cGame's state. Every state but the last is the original's. */
enum { GAME_NEW, GAME_LOAD, GAME_CLEAR_STAGE, GAME_ENTER_ROOM, GAME_RUN_ROOM, GAME_LEAVE_ROOM, GAME_STOPPED };

/* Sets up the room in the game work. If the player's copy doesn't have the room's file, it logs that and leaves
 * the game in the state GAME_STOPPED. */
void func_002A5EC0(cGame* self);

/* Gives a room its functions. */
void func_002BE708(void* modules, int room);

/* Logs that the current room uses something that the port doesn't have yet: once for each room and each text, which
 * has to be a string literal. */
void Room_LogMissing(const char* what);

#ifdef __cplusplus
}
#endif

#endif
