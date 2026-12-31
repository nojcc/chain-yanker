/* Translations of functions that were handwritten assembly in the original. Each one
 * follows that assembly one instruction at a time. Tables they read come from the
 * player's copy of the game, at the addresses the original used. */
#include "game/handwritten.h"

#include "ps2/float.h"
#include "ps2/libc.h"
#include "ps2/vu0.h"

#define YZW (PS2_VU0_Y | PS2_VU0_Z | PS2_VU0_W)
#define XY (PS2_VU0_X | PS2_VU0_Y)

/* Translation of handwritten assembly, Adjust_theta at 0x1F7D48. */
float Adjust_theta(float angle) {
    unsigned int t0, t1, t2;
    unsigned int f1, f2, f3, f12;

    f12 = ps2_float_bits(angle);
    t1 = 0x3EA2F983u; /* 1/pi */
    t0 = 0x40490FDBu; /* pi */
    f2 = t1;
    f1 = t0;
    f3 = ps2_float_mul(f12, f2);
    t0 = f12;
    f3 = ps2_float_to_fixed(f3, 0);
    t0 = (int)t0 > 0;
    t1 = f3;
    t2 = 0xFFFFFFFEu;
    /* The original uses add, which stops on overflow. That happens when the
     * conversion gives 0x7FFFFFFF and 1 is added, with a very large positive
     * angle. Unsigned arithmetic wraps instead, so the port does not crash. */
    t1 = t1 + t0;
    t1 = t1 & t2;
    f3 = t1;
    f3 = ps2_float_bits(ps2_fpu_from_int_bits(ps2_float_from_bits(f3)));
    f3 = ps2_float_mul(f3, f1);
    f12 = ps2_float_sub(f12, f3);
    return ps2_float_from_bits(f12);
}

/* Private helpers for Adjust_theta_vec: 128-bit loads and moves, and the MMI
 * operations that function uses. */
static void load_quad(unsigned int words[4], const void* source) {
    memcpy(words, source, 16);
}

static void get_quad(unsigned int words[4], int reg) {
    ps2_vu0_store(reg, words);
}

static void put_quad(int reg, const unsigned int words[4]) {
    ps2_vu0_load(reg, words);
}

static void pcgtw(unsigned int to[4], const unsigned int a[4], const unsigned int b[4]) {
    int i;
    for (i = 0; i < 4; i++) {
        to[i] = (int)a[i] > (int)b[i] ? 0xFFFFFFFFu : 0;
    }
}

static void paddw(unsigned int to[4], const unsigned int a[4], const unsigned int b[4]) {
    int i;
    for (i = 0; i < 4; i++) {
        to[i] = a[i] + b[i];
    }
}

static void pand(unsigned int to[4], const unsigned int a[4], const unsigned int b[4]) {
    int i;
    for (i = 0; i < 4; i++) {
        to[i] = a[i] & b[i];
    }
}

/* Translation of handwritten assembly, Adjust_theta_vec at 0x1F7DA0. */
void Adjust_theta_vec(float* angles) {
    unsigned int t0[4], t2[4], t3[4], t5[4], zero[4];
    const unsigned int table = 0x3BF110u;

    ps2_vu0_load(4, angles);
    ps2_vu0_load(6, (void*)table);
    load_quad(t5, (void*)(table + 0x10));
    ps2_vu0_mul(PS2_VU0_XYZ, 7, 4, 6, PS2_VU0_FROM_X);
    get_quad(t0, 4);
    load_quad(t2, (void*)(table + 0x20));
    zero[0] = zero[1] = zero[2] = zero[3] = 0;
    pcgtw(t0, t0, zero);
    ps2_vu0_to_fixed(PS2_VU0_XYZ, 7, 7, 0);
    pand(t0, t5, t0);
    get_quad(t3, 7);
    paddw(t3, t3, t0);
    pand(t3, t3, t2);
    put_quad(7, t3);
    ps2_vu0_from_int(PS2_VU0_XYZ, 7, 7);
    ps2_vu0_mul(PS2_VU0_XYZ, 7, 7, 6, PS2_VU0_FROM_Y);
    ps2_vu0_sub(PS2_VU0_XYZ, 4, 4, 7, PS2_VU0_EACH_FIELD);
    ps2_vu0_store(4, angles);
}

/* qmtc2.ni of a 32-bit value: x gets the bits, y the sign extension, z and w 0. */
static void put_word(int reg, unsigned int bits) {
    unsigned int words[4];
    words[0] = bits;
    words[1] = bits & PS2_FLOAT_SIGN ? 0xFFFFFFFFu : 0;
    words[2] = 0;
    words[3] = 0;
    put_quad(reg, words);
}

/* Translation of handwritten assembly, capVu0Sin at 0x1F7EF0. */
float capVu0Sin(float angle) {
    unsigned int f0, f12, t0, t1, a3;
    unsigned int bits[4];

    f12 = ps2_float_bits(angle);
    f0 = 0;
    if (ps2_fpu_less(ps2_float_from_bits(f12), ps2_float_from_bits(f0))) {
        f0 = 0x3FC90FDBu; /* pi/2 */
        f12 = ps2_float_add(f0, f12);
        a3 = 1;
    } else {
        f0 = 0x3FC90FDBu;
        f12 = ps2_float_sub(f0, f12);
        a3 = 0;
    }
    t0 = f12;
    put_word(6, t0);
    ps2_vu0_load(5, (void*)0x3BF140u);
    ps2_vu0_rotate(PS2_VU0_W, 6, 6);
    ps2_vu0_add(PS2_VU0_X, 4, 0, 6, PS2_VU0_FROM_X);
    ps2_vu0_mul(PS2_VU0_X, 6, 6, 6, PS2_VU0_EACH_FIELD);
    ps2_vu0_mul(YZW, 4, 4, 0, PS2_VU0_FROM_X);
    ps2_vu0_mul(PS2_VU0_XYZW, 8, 5, 6, PS2_VU0_FROM_W);
    ps2_vu0_sub(PS2_VU0_XYZW, 5, 0, 0, PS2_VU0_EACH_FIELD);
    ps2_vu0_mul(PS2_VU0_XYZW, 8, 8, 6, PS2_VU0_FROM_X);
    ps2_vu0_mul(PS2_VU0_XYZ, 8, 8, 6, PS2_VU0_FROM_X);
    ps2_vu0_add(PS2_VU0_X, 4, 4, 8, PS2_VU0_FROM_W);
    ps2_vu0_mul(XY, 8, 8, 6, PS2_VU0_FROM_X);
    ps2_vu0_add(PS2_VU0_X, 4, 4, 8, PS2_VU0_FROM_Z);
    ps2_vu0_mul(PS2_VU0_X, 8, 8, 6, PS2_VU0_FROM_X);
    ps2_vu0_add(PS2_VU0_X, 4, 4, 8, PS2_VU0_FROM_Y);
    ps2_vu0_add(PS2_VU0_X, 4, 4, 8, PS2_VU0_FROM_X);
    ps2_vu0_add(XY, 4, 5, 4, PS2_VU0_FROM_X);
    ps2_vu0_mul(PS2_VU0_X, 7, 4, 4, PS2_VU0_EACH_FIELD);
    ps2_vu0_sub(PS2_VU0_W, 7, 0, 7, PS2_VU0_FROM_X);
    ps2_vu0_sqrt(7, 3);
    ps2_vu0_add(PS2_VU0_X, 7, 0, 0, PS2_VU0_FROM_Q);
    if (a3 != 0) {
        ps2_vu0_sub(PS2_VU0_X, 4, 5, 7, PS2_VU0_FROM_X);
    } else {
        ps2_vu0_add(PS2_VU0_X, 4, 5, 7, PS2_VU0_FROM_X);
    }
    get_quad(bits, 4);
    t1 = bits[0];
    f12 = t1;
    return ps2_float_from_bits(f12);
}

/* Translation of handwritten assembly, capVu0Cos at 0x1F7FB8. */
float capVu0Cos(float angle) {
    unsigned int f0, f12, t0, t1, a3;
    unsigned int bits[4];

    f12 = ps2_float_bits(angle);
    f0 = 0;
    if (ps2_fpu_less(ps2_float_from_bits(f12), ps2_float_from_bits(f0))) {
        f0 = 0x3FC90FDBu; /* pi/2 */
        f12 = ps2_float_add(f0, f12);
        a3 = 1;
    } else {
        f0 = 0x3FC90FDBu;
        f12 = ps2_float_sub(f0, f12);
        a3 = 0;
    }
    t0 = f12;
    put_word(6, t0);
    ps2_vu0_load(5, (void*)0x3BF140u);
    ps2_vu0_rotate(PS2_VU0_W, 6, 6);
    ps2_vu0_add(PS2_VU0_X, 4, 0, 6, PS2_VU0_FROM_X);
    ps2_vu0_mul(PS2_VU0_X, 6, 6, 6, PS2_VU0_EACH_FIELD);
    ps2_vu0_mul(YZW, 4, 4, 0, PS2_VU0_FROM_X);
    ps2_vu0_mul(PS2_VU0_XYZW, 8, 5, 6, PS2_VU0_FROM_W);
    ps2_vu0_sub(PS2_VU0_XYZW, 5, 0, 0, PS2_VU0_EACH_FIELD);
    ps2_vu0_mul(PS2_VU0_XYZW, 8, 8, 6, PS2_VU0_FROM_X);
    ps2_vu0_mul(PS2_VU0_XYZ, 8, 8, 6, PS2_VU0_FROM_X);
    ps2_vu0_add(PS2_VU0_X, 4, 4, 8, PS2_VU0_FROM_W);
    ps2_vu0_mul(XY, 8, 8, 6, PS2_VU0_FROM_X);
    ps2_vu0_add(PS2_VU0_X, 4, 4, 8, PS2_VU0_FROM_Z);
    ps2_vu0_mul(PS2_VU0_X, 8, 8, 6, PS2_VU0_FROM_X);
    ps2_vu0_add(PS2_VU0_X, 4, 4, 8, PS2_VU0_FROM_Y);
    ps2_vu0_add(PS2_VU0_X, 4, 4, 8, PS2_VU0_FROM_X);
    ps2_vu0_add(XY, 4, 5, 4, PS2_VU0_FROM_X);
    ps2_vu0_mul(PS2_VU0_X, 7, 4, 4, PS2_VU0_EACH_FIELD);
    ps2_vu0_sub(PS2_VU0_W, 7, 0, 7, PS2_VU0_FROM_X);
    ps2_vu0_sqrt(7, 3);
    ps2_vu0_add(PS2_VU0_X, 7, 0, 0, PS2_VU0_FROM_Q);
    if (a3 != 0) {
        ps2_vu0_sub(PS2_VU0_X, 4, 5, 7, PS2_VU0_FROM_X);
    } else {
        ps2_vu0_add(PS2_VU0_X, 4, 5, 7, PS2_VU0_FROM_X);
    }
    ps2_vu0_add(PS2_VU0_X, 4, 5, 4, PS2_VU0_FROM_Y);
    get_quad(bits, 4);
    t1 = bits[0];
    f12 = t1;
    return ps2_float_from_bits(f12);
}

/* Translation of handwritten assembly, func_00156508 at 0x156508. */
float func_00156508(unsigned int half) {
    unsigned int v0, a0, a1, a2, a3;

    v0 = half;
    a3 = v0 << 14;
    a0 = 0x1F800000u;
    a1 = 0x28000000u;
    a0 = a0 & a3;
    a2 = 0x7FFF0000u;
    /* a0 is at most 0x1F800000, so this add cannot overflow. */
    a0 = a0 + a1;
    a2 = a2 >> 8;
    a2 = a2 & a3;
    a3 = a3 << 2;
    a2 = a2 | a0;
    a0 = 0x80000000u;
    a0 = a0 & a3;
    a3 = a2 | a0;
    return ps2_float_from_bits(a3);
}
