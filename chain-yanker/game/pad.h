/* The game's pad code. func_0031A808 reads both pads once per frame and
 * func_0031B560 turns what each one sent into a PadSample. PadRec_update then makes
 * the first one into the PadRec that the rest of the game reads. */
#ifndef GAME_PAD_H
#define GAME_PAD_H

#include "godhand/cCamera.h"
#include "godhand/capVu0.h"
#include "godhand/padWork.h"

/* Bits of PadSample.held, and of the words made from it. */
enum {
    HELD_L2 = 0x1,
    HELD_R2 = 0x2,
    HELD_L1 = 0x4,
    HELD_R1 = 0x8,
    HELD_TRIANGLE = 0x10,
    HELD_CIRCLE = 0x20,
    HELD_CROSS = 0x40,
    HELD_SQUARE = 0x80,
    HELD_SELECT = 0x100,
    HELD_L3 = 0x200,
    HELD_R3 = 0x400,
    HELD_START = 0x800,
    HELD_UP = 0x1000,
    HELD_RIGHT = 0x2000,
    HELD_DOWN = 0x4000,
    HELD_LEFT = 0x8000,
    HELD_RIGHT_STICK_UP = 0x10000,
    HELD_RIGHT_STICK_DOWN = 0x20000,
    HELD_RIGHT_STICK_LEFT = 0x40000,
    HELD_RIGHT_STICK_RIGHT = 0x80000,
    HELD_LEFT_STICK_UP = 0x100000,
    HELD_LEFT_STICK_DOWN = 0x200000,
    HELD_LEFT_STICK_LEFT = 0x400000,
    HELD_LEFT_STICK_RIGHT = 0x800000
};

void func_002BE200(void* pads);

#endif
