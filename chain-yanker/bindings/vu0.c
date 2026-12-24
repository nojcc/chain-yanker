/* The functions of Sony's VU0 math library (libvu0) that the decompilation has
 * only as MIPS assembly. chain-yanker/decomp-sources.txt lists the files with
 * the others.
 *
 * Each function leaves the VU0 registers as the original does. A matrix is four
 * rows of four floats, and a vector is a row, so row 3 holds the translation.
 * The target can be the same as a source. */
#include "bindings/vu0.h"

#include <string.h>

#include "ps2/float.h"
#include "ps2/vu0.h"

#define HALF_PI 0x3FC90FDBu

enum { ROW = 16, MATRIX = 4 * ROW };

static void* row(void* matrix, int i) {
    return (char*)matrix + i * ROW;
}

static void transpose(unsigned int target[4][4], unsigned int source[4][4]) {
    int i, j;
    for (i = 0; i < 4; i++) {
        for (j = 0; j < 4; j++) {
            target[i][j] = source[j][i];
        }
    }
}

/* Multiplies the matrix in registers first to first + 3 by the vector in
 * source, and writes the result to target. */
static void apply(int target, int first, int source) {
    ps2_vu0_mul(PS2_VU0_XYZW, PS2_VU0_ACC, first, source, PS2_VU0_FROM_X);
    ps2_vu0_madd(PS2_VU0_XYZW, PS2_VU0_ACC, first + 1, source, PS2_VU0_FROM_Y);
    ps2_vu0_madd(PS2_VU0_XYZW, PS2_VU0_ACC, first + 2, source, PS2_VU0_FROM_Z);
    ps2_vu0_madd(PS2_VU0_XYZW, target, first + 3, source, PS2_VU0_FROM_W);
}

/* dst = a * b: b happens first, then a. */
void sceVu0MulMatrix(void* dst, void* a, void* b) {
    int i;
    for (i = 0; i < 4; i++) {
        ps2_vu0_load(4 + i, row(a, i));
    }
    for (i = 0; i < 4; i++) {
        ps2_vu0_load(8, row(b, i));
        apply(9, 4, 8);
        ps2_vu0_store(9, row(dst, i));
    }
}

void sceVu0TransposeMatrix(void* a0, void* a1) {
    unsigned int source[4][4], target[4][4];
    memcpy(source, a1, MATRIX);
    transpose(target, source);
    memcpy(a0, target, MATRIX);
}

/* The inverse of a matrix that only turns and moves: the rotation transposed,
 * and the translation turned back by it and negated. */
void sceVu0InversMatrix(void* m0, void* m1) {
    unsigned int source[4][4], target[4][4];
    int i;
    memcpy(source, m1, MATRIX);
    ps2_vu0_load(4, source[3]);
    ps2_vu0_move(PS2_VU0_XYZW, 5, 4);
    ps2_vu0_sub(PS2_VU0_XYZ, 4, 4, 4, PS2_VU0_EACH_FIELD);
    ps2_vu0_move(PS2_VU0_XYZW, 9, 4);
    ps2_vu0_store(4, source[3]);
    transpose(target, source);
    for (i = 0; i < 3; i++) {
        ps2_vu0_load(6 + i, target[i]);
    }
    ps2_vu0_mul(PS2_VU0_XYZ, PS2_VU0_ACC, 6, 5, PS2_VU0_FROM_X);
    ps2_vu0_madd(PS2_VU0_XYZ, PS2_VU0_ACC, 7, 5, PS2_VU0_FROM_Y);
    ps2_vu0_madd(PS2_VU0_XYZ, 4, 8, 5, PS2_VU0_FROM_Z);
    ps2_vu0_sub(PS2_VU0_XYZ, 4, 9, 4, PS2_VU0_EACH_FIELD);
    memcpy(m0, target, 3 * ROW);
    ps2_vu0_store(4, row(m0, 3));
}

/* a0 = the matrix a1, moved by the vector a2. sceVu0CameraMatrix calls it. */
void sceVu0TransMatrix(void* a0, void* a1, void* a2);

void sceVu0TransMatrix(void* a0, void* a1, void* a2) {
    ps2_vu0_load(4, a2);
    ps2_vu0_load(5, row(a1, 3));
    ps2_vu0_add(PS2_VU0_XYZ, 5, 5, 4, PS2_VU0_EACH_FIELD);
    memmove(a0, a1, 3 * ROW);
    ps2_vu0_store(5, row(a0, 3));
}

void sceVu0CopyVector(void* v0, void* v1) {
    memmove(v0, v1, ROW);
}

/* sceVu0CopyMatrix */
void func_0030A548(void* dst, void* src) {
    memmove(dst, src, MATRIX);
}

/* Puts the sine of an angle between -pi and pi in x of register 4 and its cosine
 * in y, and zeroes register 5.
 *
 * The cosine is sin(pi/2 - |angle|), from x + c3 x^3 + c5 x^5 + c7 x^7 + c9 x^9.
 * The original reads its coefficients from the game's data. These come from a
 * minimax fit to the sine, with the last bits adjusted so that an angle of 0
 * gives exactly 0 and 1, as the original does. The sine's error grows to about
 * 0.0006 for angles close to 0, also in the original, because the root of
 * 1 - cosine^2 magnifies a wrong last bit. */
static void sine_and_cosine(float angle) {
    static const unsigned int coefficients[4] = {0x362E7C9Au, 0xB94FAF8Au, 0x3C08871Du, 0xBE2AAAA1u}; /* c9 to c3 */
    const int negative = angle < 0.0f;
    const unsigned int bits = ps2_float_bits(angle);

    ps2_vu0_set_scalar(6, ps2_float_from_bits(negative ? ps2_float_add(HALF_PI, bits) : ps2_float_sub(HALF_PI, bits)));
    ps2_vu0_load(5, coefficients);
    ps2_vu0_rotate(PS2_VU0_W, 6, 6);
    ps2_vu0_add(PS2_VU0_X, 4, 0, 6, PS2_VU0_FROM_X);
    ps2_vu0_mul(PS2_VU0_X, 6, 6, 6, PS2_VU0_EACH_FIELD);
    ps2_vu0_mul(PS2_VU0_Y | PS2_VU0_Z | PS2_VU0_W, 4, 4, 0, PS2_VU0_FROM_X);
    ps2_vu0_mul(PS2_VU0_XYZW, 8, 5, 6, PS2_VU0_FROM_W);
    ps2_vu0_sub(PS2_VU0_XYZW, 5, 0, 0, PS2_VU0_EACH_FIELD);
    ps2_vu0_mul(PS2_VU0_XYZW, 8, 8, 6, PS2_VU0_FROM_X);
    ps2_vu0_mul(PS2_VU0_XYZ, 8, 8, 6, PS2_VU0_FROM_X);
    ps2_vu0_add(PS2_VU0_X, 4, 4, 8, PS2_VU0_FROM_W);
    ps2_vu0_mul(PS2_VU0_X | PS2_VU0_Y, 8, 8, 6, PS2_VU0_FROM_X);
    ps2_vu0_add(PS2_VU0_X, 4, 4, 8, PS2_VU0_FROM_Z);
    ps2_vu0_mul(PS2_VU0_X, 8, 8, 6, PS2_VU0_FROM_X);
    ps2_vu0_add(PS2_VU0_X, 4, 4, 8, PS2_VU0_FROM_Y);
    ps2_vu0_add(PS2_VU0_X, 4, 4, 8, PS2_VU0_FROM_X);

    /* The sine is the root of 1 - cosine^2, with the angle's sign. */
    ps2_vu0_add(PS2_VU0_X | PS2_VU0_Y, 4, 5, 4, PS2_VU0_FROM_X);
    ps2_vu0_mul(PS2_VU0_X, 7, 4, 4, PS2_VU0_EACH_FIELD);
    ps2_vu0_sub(PS2_VU0_W, 7, 0, 7, PS2_VU0_FROM_X);
    ps2_vu0_sqrt(7, PS2_VU0_FROM_W);
    ps2_vu0_add(PS2_VU0_X, 7, 0, 0, PS2_VU0_FROM_Q);
    if (negative) {
        ps2_vu0_sub(PS2_VU0_X, 4, 5, 7, PS2_VU0_FROM_X);
    } else {
        ps2_vu0_add(PS2_VU0_X, 4, 5, 7, PS2_VU0_FROM_X);
    }
}

/* dst = the rotation in registers 6 to 9, times src. */
static void rotate(void* dst, void* src) {
    int i;
    for (i = 0; i < 4; i++) {
        ps2_vu0_load(4, row(src, i));
        apply(5, 6, 4);
        ps2_vu0_store(5, row(dst, i));
    }
}

/* sceVu0RotMatrixZ */
void func_0030A650(void* dst, void* src, float rz) {
    sine_and_cosine(rz);
    ps2_vu0_move(PS2_VU0_XYZW, 6, 5);
    ps2_vu0_move(PS2_VU0_XYZW, 7, 5);
    ps2_vu0_move(PS2_VU0_XYZW, 9, 0);
    ps2_vu0_sub(PS2_VU0_XYZ, 9, 9, 9, PS2_VU0_EACH_FIELD);
    ps2_vu0_rotate(PS2_VU0_XYZW, 8, 9);
    ps2_vu0_sub(PS2_VU0_ZW, 4, 4, 4, PS2_VU0_EACH_FIELD);
    ps2_vu0_add(PS2_VU0_Y, 6, 5, 4, PS2_VU0_FROM_X);
    ps2_vu0_add(PS2_VU0_X, 6, 5, 4, PS2_VU0_FROM_Y);
    ps2_vu0_sub(PS2_VU0_X, 7, 5, 4, PS2_VU0_FROM_X);
    ps2_vu0_add(PS2_VU0_Y, 7, 5, 4, PS2_VU0_FROM_Y);
    rotate(dst, src);
}

/* Starts a rotation about x or y: zeroes registers 6 to 9, then puts a 1 on the
 * diagonal in the axis's own row and in the last row. */
static void start_rotation(int axis) {
    int i;
    for (i = 6; i <= 9; i++) {
        ps2_vu0_move(PS2_VU0_XYZW, i, 5);
    }
    ps2_vu0_add(1 << axis, 6 + axis, 5, 0, PS2_VU0_FROM_W);
    ps2_vu0_add(PS2_VU0_W, 9, 5, 0, PS2_VU0_FROM_W);
    ps2_vu0_sub(PS2_VU0_ZW, 4, 4, 4, PS2_VU0_EACH_FIELD);
}

/* sceVu0RotMatrixX */
void func_0030A700(void* m0, void* m1, float rx) {
    sine_and_cosine(rx);
    start_rotation(0);
    ps2_vu0_add(PS2_VU0_Z, 7, 5, 4, PS2_VU0_FROM_X);
    ps2_vu0_add(PS2_VU0_Y, 7, 5, 4, PS2_VU0_FROM_Y);
    ps2_vu0_sub(PS2_VU0_Y, 8, 5, 4, PS2_VU0_FROM_X);
    ps2_vu0_add(PS2_VU0_Z, 8, 5, 4, PS2_VU0_FROM_Y);
    rotate(m0, m1);
}

void sceVu0RotMatrixY(void* m0, void* m1, float ry) {
    sine_and_cosine(ry);
    start_rotation(1);
    ps2_vu0_sub(PS2_VU0_Z, 6, 5, 4, PS2_VU0_FROM_X);
    ps2_vu0_add(PS2_VU0_X, 6, 5, 4, PS2_VU0_FROM_Y);
    ps2_vu0_add(PS2_VU0_X, 8, 5, 4, PS2_VU0_FROM_X);
    ps2_vu0_add(PS2_VU0_Z, 8, 5, 4, PS2_VU0_FROM_Y);
    rotate(m0, m1);
}

/* Resets VIF0 and VU0 at startup. The port has neither a VIF0 nor VU0
 * microprograms, and the registers it does have start out reset. */
void func_0030ABD8(void) {
}
