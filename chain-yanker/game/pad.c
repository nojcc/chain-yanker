/* The parts of the game's pad code that the decompilation has no C for, and the
 * data that the pad code uses. */
#include "game/pad.h"

#include <math.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "game/decomp.h"
#include "godhand/cCamera.h"
#include "godhand/gameWork.h"

_Static_assert(offsetof(PadInput, repeat) == 0x18 && offsetof(PadInput, rawSticks) == 0x60 &&
                   offsetof(PadInput, leftX) == 0x70 && sizeof(PadInput) == 0x7C,
               "PadRec_update reads these by their offsets");

/* The PS2 needs these on a multiple of 64 bytes, but the port only of a word. More
 * than 32 would keep the run-time checks from guarding them. */
_Alignas(16) unsigned char D_005E8140[PAD_WORK_SIZE];

/* The current camera, or NULL while there is none. */
struct cCamera* D_005CAFF0;

/* A recording of a pad to play back: the frame it's at, its length and its data,
 * 32 bytes for each frame. */
int D_00755800, D_00755804;
char* D_00755840;

/* The buttons that confirm and cancel, which depend on the language. */
long long D_003C3D38, D_003C3D40, D_003C3D48;

/* Messages for when the pads can't be opened, which are only passed on. */
char D_00450D80[1], D_00450D90[1], D_00450DA8[1];

/* What sets each of the 64 bits in PadRec's words: here, one button each. */
#define ONE_EACH(i) [i] = 1u << (i)
#define MADE_UP_TABLE ONE_EACH(0), ONE_EACH(1), ONE_EACH(2), ONE_EACH(3), ONE_EACH(4), ONE_EACH(5), ONE_EACH(6), ONE_EACH(7), ONE_EACH(8), ONE_EACH(9), ONE_EACH(10), ONE_EACH(11), ONE_EACH(12), ONE_EACH(13), ONE_EACH(14), ONE_EACH(15), ONE_EACH(16), ONE_EACH(17), ONE_EACH(18), ONE_EACH(19), ONE_EACH(20), ONE_EACH(21), ONE_EACH(22), ONE_EACH(23)

/* In Japanese. */
unsigned D_003C3D50[64] = {MADE_UP_TABLE};

/* In every other language. */
unsigned D_003C3E50[64] = {MADE_UP_TABLE};

int func_0031AF40(void* pads, int pad);
int func_0031AF70(int value);
void func_0031BDC8(char* pads);

#pragma STDC FP_CONTRACT OFF

/* The original works the angle out with a polynomial, and this uses the C library.
 * Like the original, it takes a number that's nearly 0 as 0. */
float capVu0Atan2(float y, float x) {
    const float nearZero = 1e-5f;
    if (fabsf(x) < nearZero && fabsf(y) < nearZero) {
        return 0.0f;
    }
    if (fabsf(x) < nearZero) {
        x = 0.0f;
    } else if (fabsf(y) < nearZero) {
        y = y < 0.0f ? -0.0f : 0.0f;
    }
    return atan2f(y, x);
}

float Adjust_theta(float angle) {
    const float pi = 3.14159274f;
    int halfTurns = (int)(angle * 0.318309873f);
    if (angle > 0.0f) {
        halfTurns++;
    }
    return angle - (float)(halfTurns & ~1) * pi;
}

/* Turns a stick's two bytes into a position. Each is 0 until the stick is halfway
 * out, but once one of them is, the other is used in full, so that a stick pushed
 * most of the way can point anywhere. Both bytes are inverted. */
static void ConvertStick(const unsigned char* data, signed char* x, signed char* y) {
    *x = (signed char)func_0031AF70((signed char)(0xFF - data[0]));
    *y = (signed char)func_0031AF70((signed char)data[1]);
    if ((*x > 0x40 || *x < -0x40) && *y == 0) {
        *y = (signed char)(data[1] + 0x80);
    }
}

static void ConvertStickX(const unsigned char* data, signed char* x) {
    if (*x == 0) {
        *x = (signed char)(0x7F - data[0]);
    }
}

static void SetFromStick(PadInput* input, signed char value, unsigned int positive, unsigned int negative) {
    if (value > 0x50) {
        input->held |= positive;
    } else if (value < -0x50) {
        input->held |= negative;
    }
}

/* A button that was just pressed counts as pressed for this frame. It does again
 * after a wait, and then at shorter intervals. */
static void Repeat(unsigned int bit, int pressed, int held, int first, int next, unsigned int* repeat,
                   signed char* wait) {
    *repeat &= ~bit;
    if (pressed) {
        *repeat |= bit;
        *wait = (signed char)first;
    } else if (!held) {
        *wait = 0;
    } else if (*wait != 0) {
        (*wait)--;
    } else {
        *repeat |= bit;
        *wait = (signed char)next;
    }
}

static float CameraAngle(void) {
    float x, z;
    if (D_005CAFF0 == NULL) {
        return 0.0f;
    }
    x = D_005CAFF0->target.x - D_005CAFF0->eye.x;
    z = D_005CAFF0->target.z - D_005CAFF0->eye.z;
    return capVu0Atan2(x, z);
}

void func_0031B560(void* pads, PadInput* input, int pad) {
    unsigned char nothing[32] = {[4] = 0x80, [5] = 0x80, [6] = 0x80, [7] = 0x80};
    const unsigned char* data = nothing;
    int frames, i;

    if (pad == 1) {
        func_0031BDC8(pads);
        data = (unsigned char*)pads + 0x100;
    } else if (pad == 2) {
        data = (unsigned char*)pads + 0x480;
    }

    input->heldOld = input->held;
    input->held = (unsigned int)(data[2] << 8 | data[3]);
    if (input->stickIsDpad) {
        /* This uses the stick's position in the last frame. */
        if (!(input->held & (HELD_LEFT | HELD_RIGHT))) {
            if (input->rawSticks[2] > 0xB0) {
                input->held |= HELD_LEFT;
            } else if (input->rawSticks[2] < 0x50) {
                input->held |= HELD_RIGHT;
            }
        }
        if (!(input->held & (HELD_UP | HELD_DOWN))) {
            if (input->rawSticks[3] > 0xB0) {
                input->held |= HELD_UP;
            } else if (input->rawSticks[3] < 0x50) {
                input->held |= HELD_DOWN;
            }
        }
    }

    /* The two sticks have slightly different limits here, as in the original. */
    ConvertStick(&data[4], &input->rightX, &input->rightY);
    if (input->rightY > 0x40 || input->rightY < -0x30) {
        ConvertStickX(&data[4], &input->rightX);
    }
    ConvertStick(&data[6], &input->leftX, &input->leftY);
    if (input->leftY > 0x40 || input->leftY < -0x40) {
        ConvertStickX(&data[6], &input->leftX);
    }
    SetFromStick(input, input->leftX, HELD_LEFT_STICK_RIGHT, HELD_LEFT_STICK_LEFT);
    SetFromStick(input, input->leftY, HELD_LEFT_STICK_UP, HELD_LEFT_STICK_DOWN);
    SetFromStick(input, input->rightX, HELD_RIGHT_STICK_RIGHT, HELD_RIGHT_STICK_LEFT);
    SetFromStick(input, input->rightY, HELD_RIGHT_STICK_UP, HELD_RIGHT_STICK_DOWN);

    input->pressed = input->held & ~input->heldOld;
    input->released = input->heldOld & ~input->held;

    memcpy(input->rawSticks, &data[4], sizeof(input->rawSticks));
    input->pressRight = data[8];
    input->pressLeft = data[9];
    input->pressUp = data[10];
    input->pressDown = data[11];
    input->pressTriangle = data[12];
    input->pressCircle = data[13];
    input->pressCross = data[14];
    input->pressSquare = data[15];
    memcpy(input->pressShoulder, &data[16], sizeof(input->pressShoulder));

    input->connected = (unsigned char)func_0031AF40(pads, pad);
    input->angle = capVu0Atan2((float)-input->leftX, (float)input->leftY);
    input->worldAngle = Adjust_theta(input->angle + CameraAngle());

    /* The waits are in frames, so there are twice as many at 60 frames a second. */
    frames = D_007474A0.unk569 == 1 ? 2 : 1;
    for (i = 0; i < 32; i++) {
        const unsigned int bit = 1u << i;
        const int pressed = (input->pressed & bit) != 0;
        const int held = (input->held & bit) != 0;
        Repeat(bit, pressed, held, 10 * frames, 2 * frames, &input->repeat, &input->wait[i]);
        Repeat(bit, pressed, held, 6 * frames, 2 * frames, &input->repeatSoon, &input->waitSoon[i]);
    }
}
