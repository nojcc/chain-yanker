/* Replaces godhand/fpu.h from the decompilation. The include path puts this
 * folder first, so game code that includes "godhand/fpu.h" gets this file. */
#ifndef GODHAND_FPU_H
#define GODHAND_FPU_H

#include "ps2/float.h"

/* sqrt.s */
#define FPU_SQRT_S(dst, src) ((void)((dst) = ps2_fpu_sqrt(src)))

/* abs.s, in place. */
#define FPU_ABS_S(x) ((void)((x) = ps2_float_from_bits(ps2_float_bits(x) & ~PS2_FLOAT_SIGN)))

/* abs.s, to another variable. */
#define FPU_ABS_S_TO(dst, src) ((void)((dst) = ps2_float_from_bits(ps2_float_bits(src) & ~PS2_FLOAT_SIGN)))

static __inline__ float fpu_absInPlace(float x) {
    FPU_ABS_S(x);
    return x;
}

/* div.s. The nop in its name is only for the timing. */
#define FPU_NOP_DIV_S(dst, a, b)                                                                                       \
    ((void)((dst) = ps2_float_from_bits(ps2_float_div(ps2_float_bits(a), ps2_float_bits(b)))))

/* cvt.w.s: the integer's bits, still in a float. */
#define FPU_CVT_W_S(dst, src) ((void)((dst) = ps2_fpu_to_int_bits(src)))

/* cvt.s.w: the other way round, from an integer's bits in a float. */
#define FPU_CVT_S_W(dst, src) ((void)((dst) = ps2_fpu_from_int_bits(src)))

/* mtc1, then cvt.s.w: a whole number as a float, with the bits that don't fit cut off. */
#define FPU_FROM_INT_F4(dst, n) ((void)((dst) = ps2_fpu_from_int_bits(ps2_float_from_bits((unsigned int)(n)))))

/* One more, unless a and b are equal. */
#define FPU_INC_IF_NE_S(n, a, b) ((void)((n) += !ps2_fpu_equal(a, b)))

/* mfc1: the bits of a float in an integer. */
#define FPU_MFC1(dst, src) ((void)((dst) = (int)ps2_float_bits(src)))

/* A float cut off to an integer, or 0 if it's negative. */
static __inline__ unsigned int fpu_truncNonNeg(float f) {
    unsigned int integer;
    if (f < 0.0f) {
        return 0;
    }
    FPU_CVT_W_S(f, f);
    FPU_MFC1(integer, f);
    return integer;
}

#endif
