/* The game's pad code. func_0031A808 reads both pads once per frame and
 * func_0031B560 turns what each one sent into a PadInput. PadRec_update then makes
 * the first one into the PadRec that the rest of the game reads. */
#ifndef GAME_PAD_H
#define GAME_PAD_H

/* Bits of PadInput.held, and of the words made from it. */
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

/* What func_0031B560 makes. The game work starts with one for each pad. The
 * decompilation's PadSample describes the parts that PadRec_update reads. */
typedef struct PadInput {
    unsigned int held;              /* 0x00 HELD_* */
    unsigned int heldOld;           /* 0x04 the last frame's */
    unsigned int pressed;           /* 0x08 held now but not in the last frame */
    unsigned int released;          /* 0x0C the other way round */
    int stickIsDpad;                /* 0x10 the left stick also works as the d-pad */
    unsigned char connected;        /* 0x14 */
    char unk15[3];                  /* 0x15 */
    unsigned int repeat;            /* 0x18 pressed, then again and again while it's held */
    unsigned int repeatSoon;        /* 0x1C the same, with a shorter first wait */
    signed char wait[32];           /* 0x20 frames until each button repeats */
    signed char waitSoon[32];       /* 0x40 */
    unsigned char rawSticks[4];     /* 0x60 right X and Y, left X and Y. 0xFF is left or up */
    unsigned char pressUp;          /* 0x64 how hard each button is pressed */
    unsigned char pressDown;        /* 0x65 */
    unsigned char pressLeft;        /* 0x66 */
    unsigned char pressRight;       /* 0x67 */
    unsigned char pressTriangle;    /* 0x68 */
    unsigned char pressCross;       /* 0x69 */
    unsigned char pressSquare;      /* 0x6A */
    unsigned char pressCircle;      /* 0x6B */
    unsigned char pressShoulder[4]; /* 0x6C L1, R1, L2, R2 */
    signed char leftX;              /* 0x70 the sticks, 0 in the middle. Right and up are positive */
    signed char leftY;              /* 0x71 */
    signed char rightX;             /* 0x72 */
    signed char rightY;             /* 0x73 */
    float angle;                    /* 0x74 of the left stick: 0 is up, and left is positive */
    float worldAngle;               /* 0x78 the same, turned by the camera's direction */
} PadInput;

/* Both pads' work: what each one sent, how far its setup is, and vibration. */
enum { PAD_WORK_SIZE = 0x500 };
extern unsigned char D_005E8140[PAD_WORK_SIZE];

void func_002BE200(void* pads);

/* Reads the pad work into input. Pad 1 is the first and 2 the second. 0 is a pad
 * with nothing held, which is what the game uses for its second one. */
void func_0031B560(void* pads, PadInput* input, int pad);

/* The angle of (y, x), from -pi to pi. */
float capVu0Atan2(float y, float x);
/* An angle brought into the range from -pi to pi. */
float Adjust_theta(float angle);

#endif
