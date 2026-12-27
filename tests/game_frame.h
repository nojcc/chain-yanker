// Runs the game without a room, because none can start in the port.
#ifndef TESTS_GAME_FRAME_H
#define TESTS_GAME_FRAME_H

#include "game/game.h"
#include "game_memory.h"

extern "C" {
#include "game/room.h"
}

// Runs a frame, but keeps the game from starting a room.
inline void RunFrameWithoutRoom() {
    constexpr unsigned char kNothingToDo = 6; // the game has no such state
    if (D_005CAC90.state == GAME_ENTER_ROOM) {
        D_005CAC90.state = kNothingToDo;
    }
    Game_RunFrame();
}

#endif
