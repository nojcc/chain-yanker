/* Replaces godhand/fpu.h from the decompilation. The include path puts this
 * folder first, so game code that includes "godhand/fpu.h" gets this file. */
#ifndef GODHAND_FPU_H
#define GODHAND_FPU_H

#include "ps2/float.h"

/* sqrt.s */
#define FPU_SQRT_S(dst, src) ((void)((dst) = ps2_fpu_sqrt(src)))

/* cvt.w.s: the integer's bits, still in a float. */
#define FPU_CVT_W_S(dst, src) ((void)((dst) = ps2_fpu_to_int_bits(src)))

/* mfc1: the bits of a float in an integer. */
#define FPU_MFC1(dst, src) ((void)((dst) = (int)ps2_float_bits(src)))

#endif
