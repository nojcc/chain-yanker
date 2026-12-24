/* The state of a DualShock 2, as read from the keyboard and SDL gamepads. */
#ifndef PLATFORM_PAD_H
#define PLATFORM_PAD_H

#include <stdbool.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/* Bits of PadState.buttons, in the order the DualShock 2 sends them. */
enum {
    PAD_SELECT = 0x0001,
    PAD_L3 = 0x0002,
    PAD_R3 = 0x0004,
    PAD_START = 0x0008,
    PAD_UP = 0x0010,
    PAD_RIGHT = 0x0020,
    PAD_DOWN = 0x0040,
    PAD_LEFT = 0x0080,
    PAD_L2 = 0x0100,
    PAD_R2 = 0x0200,
    PAD_L1 = 0x0400,
    PAD_R1 = 0x0800,
    PAD_TRIANGLE = 0x1000,
    PAD_CIRCLE = 0x2000,
    PAD_CROSS = 0x4000,
    PAD_SQUARE = 0x8000
};

/* Indexes into PadState.pressure, in the order the DualShock 2 sends them. */
enum {
    PAD_PRESSURE_RIGHT,
    PAD_PRESSURE_LEFT,
    PAD_PRESSURE_UP,
    PAD_PRESSURE_DOWN,
    PAD_PRESSURE_TRIANGLE,
    PAD_PRESSURE_CIRCLE,
    PAD_PRESSURE_CROSS,
    PAD_PRESSURE_SQUARE,
    PAD_PRESSURE_L1,
    PAD_PRESSURE_R1,
    PAD_PRESSURE_L2,
    PAD_PRESSURE_R2,
    PAD_PRESSURE_COUNT
};

#define PAD_PORTS 2
#define PAD_STICK_CENTER 0x80

typedef struct PadState {
    uint16_t buttons; /* a set bit is a held button */
    uint8_t right_x;  /* 0 is left or up, 0xFF is right or down */
    uint8_t right_y;
    uint8_t left_x;
    uint8_t left_y;
    uint8_t pressure[PAD_PRESSURE_COUNT]; /* 0 is released, 0xFF is fully pressed */
} PadState;

/* Copies the latest state of a port's pad. Returns false, with nothing held, if
 * the port has no pad. Any thread can call this. */
bool Platform_GetPad(int port, PadState* state);

#ifdef __cplusplus
}
#endif

#endif
