/* Checks the replacements for godhand/vu0.h and godhand/fpu.h against what the
 * instructions are documented to do. Expected values are worked out by hand.
 * Built as C89 and as C++98, the two languages game code is written in. */
#include "godhand/fpu.h"
#include "godhand/vu0.h"

#include <stdio.h>
#include <string.h>

#define MAX 0x7F7FFFFFu /* the largest number */
#define NEG_MAX 0xFF7FFFFFu
#define NEG_ZERO 0x80000000u
#define ONE 0x3F800000u
#define TWO 0x40000000u
#define DENORMAL 0x00400000u
#define INFINITE 0x7F800000u
#define NOT_A_NUMBER 0x7FC00000u

static int failures;

static void check(int line, unsigned int actual, unsigned int expected) {
    if (actual != expected) {
        printf("line %d: got 0x%08X, expected 0x%08X\n", line, actual, expected);
        failures++;
    }
}

static void check_floats(int line, const float* v, float x, float y, float z, float w) {
    check(line, ps2_float_bits(v[0]), ps2_float_bits(x));
    check(line, ps2_float_bits(v[1]), ps2_float_bits(y));
    check(line, ps2_float_bits(v[2]), ps2_float_bits(z));
    check(line, ps2_float_bits(v[3]), ps2_float_bits(w));
}

static void check_words(int line, const void* v, unsigned int x, unsigned int y, unsigned int z, unsigned int w) {
    unsigned int bits[4];
    memcpy(bits, v, sizeof bits);
    check(line, bits[0], x);
    check(line, bits[1], y);
    check(line, bits[2], z);
    check(line, bits[3], w);
}

#define CHECK(actual, expected) check(__LINE__, actual, expected)
#define CHECK_FLOATS(v, x, y, z, w) check_floats(__LINE__, v, x, y, z, w)
#define CHECK_WORDS(v, x, y, z, w) check_words(__LINE__, v, x, y, z, w)

static void test_add(void) {
    CHECK(ps2_float_add(ONE, TWO), 0x40400000u);                 /* 1 + 2 = 3 */
    CHECK(ps2_float_sub(ONE, TWO), 0xBF800000u);                 /* 1 - 2 = -1 */
    CHECK(ps2_float_add(ONE, 0x33C00000u), ONE);                 /* 1 + 1.5 * 2^-24: cut off, not rounded up */
    CHECK(ps2_float_add(0x3F800001u, 0x3F800000u), 0x40000000u); /* 2 + 2^-23: the last bit is lost */
    CHECK(ps2_float_sub(ONE, 0x33800000u), 0x3F7FFFFFu);         /* 1 - 2^-24 is exact */
    CHECK(ps2_float_sub(ONE, 0x33000000u), ONE);                 /* 1 - 2^-25: below the one extra bit */
    CHECK(ps2_float_sub(ONE, ONE), 0);
    CHECK(ps2_float_add(NEG_ZERO, NEG_ZERO), NEG_ZERO);
    CHECK(ps2_float_add(NEG_ZERO, 0), 0);
    CHECK(ps2_float_add(DENORMAL, DENORMAL), 0); /* denormals are zero */
    CHECK(ps2_float_add(DENORMAL, ONE), ONE);
    CHECK(ps2_float_sub(0x00800001u, 0x00800000u), 0); /* the result would be a denormal */
    CHECK(ps2_float_add(MAX, MAX), MAX);
    CHECK(ps2_float_sub(NEG_MAX, MAX), NEG_MAX);
    CHECK(ps2_float_sub(INFINITE, INFINITE), 0); /* a NaN in IEEE arithmetic */
    CHECK(ps2_float_add(NOT_A_NUMBER, NEG_MAX), 0);
}

static void test_multiply_and_divide(void) {
    CHECK(ps2_float_mul(0x40400000u, 0xBF000000u), 0xBFC00000u); /* 3 * -0.5 = -1.5 */
    CHECK(ps2_float_mul(0x3F800001u, 0x3FC00000u), 0x3FC00001u); /* 1.5 + 1.5 * 2^-23: cut off */
    CHECK(ps2_float_mul(0x7F000000u, TWO), MAX);                 /* 2^127 * 2 */
    CHECK(ps2_float_mul(0x7F000000u, 0xC0000000u), NEG_MAX);
    CHECK(ps2_float_mul(0x00800000u, 0x3F000000u), 0); /* 2^-126 / 2 */
    CHECK(ps2_float_mul(0x00800000u, 0xBF000000u), NEG_ZERO);
    CHECK(ps2_float_mul(0, INFINITE), 0); /* a NaN in IEEE arithmetic */
    CHECK(ps2_float_mul(DENORMAL, MAX), 0);
    CHECK(ps2_float_div(0x40C00000u, TWO), 0x40400000u); /* 6 / 2 = 3 */
    CHECK(ps2_float_div(ONE, 0x40400000u), 0x3EAAAAAAu); /* 1 / 3, cut off */
    CHECK(ps2_float_div(ONE, 0), MAX);
    CHECK(ps2_float_div(0xBF800000u, 0), NEG_MAX);
    CHECK(ps2_float_div(ONE, NEG_ZERO), NEG_MAX);
    CHECK(ps2_float_div(0, 0), MAX);
    CHECK(ps2_float_div(ONE, DENORMAL), MAX);
    CHECK(ps2_float_div(0, ONE), 0);
    CHECK(ps2_float_div(0x00800000u, TWO), 0);
}

static void test_square_root(void) {
    CHECK(ps2_float_sqrt(0x40800000u), TWO);         /* 4 */
    CHECK(ps2_float_sqrt(0x41100000u), 0x40400000u); /* 9 */
    CHECK(ps2_float_sqrt(0x3E800000u), 0x3F000000u); /* 0.25 */
    CHECK(ps2_float_sqrt(0x40A00000u), 0x400F1BBCu); /* 5: 2.2360679..., cut off */
    CHECK(ps2_float_sqrt(0xC0800000u), TWO);         /* -4 */
    CHECK(ps2_float_sqrt(NEG_ZERO), 0);
    CHECK(ps2_float_sqrt(DENORMAL), 0);
}

static void test_compare_and_convert(void) {
    CHECK(ps2_float_max(ONE, TWO), TWO);
    CHECK(ps2_float_min(0xBF800000u, 0xC0000000u), 0xC0000000u); /* min(-1, -2) = -2 */
    CHECK(ps2_float_max(NEG_ZERO, 0), 0);
    CHECK(ps2_float_min(0, NEG_ZERO), NEG_ZERO);
    CHECK(ps2_float_to_fixed(0x3FC00000u, 4), 24);          /* 1.5 * 16 */
    CHECK(ps2_float_to_fixed(0x3FFFFFFFu, 0), 1);           /* 1.9999999 */
    CHECK(ps2_float_to_fixed(0xBFFFFFFFu, 0), 0xFFFFFFFFu); /* -1.9999999 becomes -1 */
    CHECK(ps2_float_to_fixed(0x3F7FFFFFu, 0), 0);
    CHECK(ps2_float_to_fixed(0x4EFFFFFFu, 0), 0x7FFFFF80u); /* the largest float below 2^31 */
    CHECK(ps2_float_to_fixed(0x4F000000u, 0), 0x7FFFFFFFu); /* 2^31 doesn't fit */
    CHECK(ps2_float_to_fixed(0xCF000000u, 0), 0x80000000u); /* -2^31 does */
    CHECK(ps2_float_to_fixed(0xD0000000u, 0), 0x80000000u);
    CHECK(ps2_float_to_fixed(NOT_A_NUMBER, 0), 0x7FFFFFFFu);
    CHECK(ps2_float_to_fixed(DENORMAL, 4), 0);
}

static void test_fpu(void) {
    float f;
    int i;
    FPU_SQRT_S(f, 6.25f);
    CHECK(ps2_float_bits(f), 0x40200000u);
    FPU_SQRT_S(f, ps2_float_from_bits(NEG_ZERO));
    CHECK(ps2_float_bits(f), NEG_ZERO);
    FPU_SQRT_S(f, -9.0f);
    CHECK(ps2_float_bits(f), 0x40400000u);
    f = -2.75f;
    FPU_CVT_W_S(f, f);
    FPU_MFC1(i, f);
    CHECK((unsigned int)i, 0xFFFFFFFEu);
    f = 100.9f;
    FPU_CVT_W_S(f, f);
    FPU_MFC1(i, f);
    CHECK((unsigned int)i, 100);
    f = 1e10f;
    FPU_CVT_W_S(f, f);
    FPU_MFC1(i, f);
    CHECK((unsigned int)i, 0x7FFFFFFFu);
    FPU_CVT_S_W(f, ps2_float_from_bits(0));
    CHECK(ps2_float_bits(f), 0);
    FPU_CVT_S_W(f, ps2_float_from_bits(5));
    CHECK(ps2_float_bits(f), 0x40A00000u);
    FPU_CVT_S_W(f, ps2_float_from_bits(0xFFFFFFFEu)); /* -2 */
    CHECK(ps2_float_bits(f), 0xC0000000u);
    FPU_CVT_S_W(f, ps2_float_from_bits(0x01FFFFFFu)); /* 25 bits: the last one is cut off */
    CHECK(ps2_float_bits(f), 0x4BFFFFFFu);
    FPU_CVT_S_W(f, ps2_float_from_bits(0x80000000u));
    CHECK(ps2_float_bits(f), 0xCF000000u);
    i = 7;
    FPU_INC_IF_NE_S(i, 2.0f, 2.0f);
    CHECK(i, 7);
    FPU_INC_IF_NE_S(i, 0.0f, ps2_float_from_bits(NEG_ZERO));
    CHECK(i, 7);
    FPU_INC_IF_NE_S(i, 0.0f, ps2_float_from_bits(DENORMAL)); /* it counts as 0 */
    CHECK(i, 7);
    FPU_INC_IF_NE_S(i, 2.0f, 2.5f);
    CHECK(i, 8);
    CHECK(fpu_truncNonNeg(255.99f), 255);
    CHECK(fpu_truncNonNeg(0.0f), 0);
    CHECK(fpu_truncNonNeg(-0.5f), 0);
    CHECK(fpu_truncNonNeg(-300.0f), 0);

    f = -2.5f;
    CHECK(ps2_float_bits(fpu_absInPlace(f)), 0x40200000u);
    CHECK(ps2_float_bits(f), 0xC0200000u);
    FPU_ABS_S(f);
    CHECK(ps2_float_bits(f), 0x40200000u);
    f = ps2_float_from_bits(NEG_ZERO);
    FPU_ABS_S(f);
    CHECK(ps2_float_bits(f), 0);

    FPU_ABS_S_TO(f, -3.0f);
    CHECK(ps2_float_bits(f), 0x40400000u);
    FPU_ABS_S_TO(f, ps2_float_from_bits(NEG_ZERO));
    CHECK(ps2_float_bits(f), 0);

    FPU_NOP_DIV_S(f, 1.0f, 3.0f);
    CHECK(ps2_float_bits(f), 0x3EAAAAAAu); /* rounded to nearest it would end in B */
    FPU_NOP_DIV_S(f, -7.0f, 2.0f);
    CHECK(ps2_float_bits(f), 0xC0600000u);
    FPU_NOP_DIV_S(f, 1.0f, 0.0f);
    CHECK(ps2_float_bits(f), PS2_FLOAT_MAX);

    CHECK(ps2_fpu_less(1.0f, 2.0f), 1);
    CHECK(ps2_fpu_less(2.0f, 1.0f), 0);
    CHECK(ps2_fpu_less(1.0f, 1.0f), 0);
    CHECK(ps2_fpu_less(-2.0f, -1.0f), 1);
    CHECK(ps2_fpu_less(-1.0f, -2.0f), 0);
    CHECK(ps2_fpu_less(0.0f, ps2_float_from_bits(NEG_ZERO)), 0);
    CHECK(ps2_fpu_less(ps2_float_from_bits(NEG_ZERO), 0.0f), 0);
    CHECK(ps2_fpu_less(ps2_float_from_bits(DENORMAL), 1.0f), 1); /* a denormal counts as 0 */
    CHECK(ps2_fpu_less(ps2_float_from_bits(NEG_ZERO), ps2_float_from_bits(DENORMAL)), 0);
    CHECK(ps2_fpu_less(-1.0f, 1.0f), 1);
    CHECK(ps2_fpu_less(ps2_float_from_bits(MAX), ps2_float_from_bits(MAX)), 0);
}

static void test_load_and_store(void) {
    static vu0_q128_t global;
    unsigned int words[4] = {0x7FA00001u, 0xFFFFFFFFu, 1, 0x12345678u}; /* a signalling NaN, and no floats at all */
    float zero[4] = {9, 9, 9, 9};
    float pair[8] = {1, 2, 3, 4, 5, 6, 7, 8};
    float out[8] = {0, 0, 0, 0, 0, 0, 0, 0};
    unsigned int copy[4];

    VU0_LQC2(31, words, 0);
    VU0_SQC2(31, copy, 0);
    CHECK_WORDS(copy, 0x7FA00001u, 0xFFFFFFFFu, 1, 0x12345678u);
    VU0_LQC2(1, pair, 16);
    VU0_SQC2_MEM(1, out, 0x10);
    CHECK_FLOATS(out, 0, 0, 0, 0);
    CHECK_FLOATS(out + 4, 5, 6, 7, 8);
    VU0_LQC2_SQC2_MEM(2, out, pair);
    CHECK_FLOATS(out, 1, 2, 3, 4);

    /* $vf0 is (0, 0, 0, 1) and can't be changed. */
    VU0_SQC2_VF0(zero, 0);
    CHECK_FLOATS(zero, 0, 0, 0, 1);
    VU0_LQC2(0, pair, 0);
    VU0_VADD_XYZW(0, 1, 1);
    VU0_SQC2_VF0_MEM(out, 0x10);
    CHECK_FLOATS(out + 4, 0, 0, 0, 1);
    VU0_SQC2_VF0_AT(global);
    CHECK_WORDS(&global, 0, 0, 0, ONE);
}

static void test_arithmetic(void) {
    float a[4] = {1, 2, 3, 4};
    float b[4] = {10, 20, 30, 40};
    float v[4];

    VU0_LQC2(1, a, 0);
    VU0_LQC2(2, b, 0);
    VU0_VADD_XYZW(3, 1, 2);
    VU0_SQC2(3, v, 0);
    CHECK_FLOATS(v, 11, 22, 33, 44);
    VU0_VSUB_XYZW(3, 2, 1);
    VU0_SQC2(3, v, 0);
    CHECK_FLOATS(v, 9, 18, 27, 36);
    VU0_VMUL_XYZW(3, 1, 2);
    VU0_SQC2(3, v, 0);
    CHECK_FLOATS(v, 10, 40, 90, 160);
    VU0_VMULX_XYZW(3, 1, 2);
    VU0_SQC2(3, v, 0);
    CHECK_FLOATS(v, 10, 20, 30, 40);

    /* Fields outside the mask keep their value. */
    VU0_VMOVE_XYZW(4, 1);
    VU0_VADD_XYZ(4, 1, 2);
    VU0_SQC2(4, v, 0);
    CHECK_FLOATS(v, 11, 22, 33, 4);
    VU0_VADD_W(4, 1, 2);
    VU0_SQC2(4, v, 0);
    CHECK_FLOATS(v, 11, 22, 33, 44);
    VU0_VSUB_XYZ(4, 1, 2);
    VU0_SQC2(4, v, 0);
    CHECK_FLOATS(v, -9, -18, -27, 44);
    VU0_VSUB_W(4, 1, 2);
    VU0_SQC2(4, v, 0);
    CHECK_FLOATS(v, -9, -18, -27, -36);
    VU0_VMUL_XYZ(4, 1, 2);
    VU0_SQC2(4, v, 0);
    CHECK_FLOATS(v, 10, 40, 90, -36);
    VU0_VSUB_XZ(4, 2, 1);
    VU0_SQC2(4, v, 0);
    CHECK_FLOATS(v, 9, 40, 27, -36);
    VU0_VMUL_XZ(4, 1, 1);
    VU0_SQC2(4, v, 0);
    CHECK_FLOATS(v, 1, 40, 9, -36);
    VU0_VADDY_X(4, 2);
    VU0_SQC2(4, v, 0);
    CHECK_FLOATS(v, 30, 40, 9, -36);
    VU0_VADDZ_X(4, 1, 2);
    VU0_SQC2(4, v, 0);
    CHECK_FLOATS(v, 31, 40, 9, -36);
    VU0_VSUBX_XYZ(4, 2, 1);
    VU0_SQC2(4, v, 0);
    CHECK_FLOATS(v, 9, 19, 29, -36);

    /* The broadcast field is read before the target changes. */
    VU0_VMOVE_XYZW(4, 1);
    VU0_LOAD_SCALAR(5, 2.0f);
    VU0_VMULX_XYZ(5, 4, 5);
    VU0_SQC2(5, v, 0);
    CHECK_FLOATS(v, 2, 4, 6, 0);

    VU0_VMR32_XYZW(1, 1);
    VU0_SQC2(1, v, 0);
    CHECK_FLOATS(v, 2, 3, 4, 1);
}

static void test_memory_helpers(void) {
    float a[4] = {1, 2, 3, 4};
    float b[4] = {10, 20, 30, 40};
    float v[8] = {0, 0, 0, 0, 5, 6, 7, 8};
    float* at = v;

    VU0_VADD_XYZ_PTR(v, a, b);
    CHECK_FLOATS(v, 11, 22, 33, 4);
    VU0_VADD_XYZ_IP(v, 16, b);
    CHECK_FLOATS(v + 4, 15, 26, 37, 8);
    VU0_VSUB_XYZ_IP(v, 16, a);
    CHECK_FLOATS(v + 4, 14, 24, 34, 8);
    VU0_VSUB_XYZ_MEM(v, 0, b, a);
    CHECK_FLOATS(v, 9, 18, 27, 40);
    VU0_ZERO_VSUB_XYZ_MEM(v, 16, a, b);
    CHECK_FLOATS(v + 4, -9, -18, -27, 4);
    VU0_ZERO_VSUB_XYZ_TO(v, 0, a, b);
    CHECK_FLOATS(v, -9, -18, -27, 4);
    /* The target becomes (0, 0, 0, 1) before the operands are read. */
    VU0_ZERO_VSUB_XYZ_MEM(a, 0, a, b);
    CHECK_FLOATS(a, -10, -20, -30, 1);
    VU0_VSCALE_XYZ_MEM(v, 0, -2.0f);
    CHECK_FLOATS(v, 18, 36, 54, 4);
    VU0_VADDX_XYZ_MEM(v, 0, 0.5f);
    CHECK_FLOATS(v, 18.5f, 36.5f, 54.5f, 4);
    /* The address is only worked out once. */
    VU0_VADD_XYZ_IP(at++, 0, b);
    CHECK((unsigned int)(at - v), 1);
    CHECK_FLOATS(v, 28.5f, 56.5f, 84.5f, 4);
}

static void test_matrix_and_cross_product(void) {
    float rows[4][4] = {{1, 2, 3, 4}, {5, 6, 7, 8}, {9, 10, 11, 12}, {13, 14, 15, 16}};
    float point[4] = {2, 3, 4, 5};
    float x[4] = {1, 0, 0, 7};
    float y[4] = {0, 1, 0, 7};
    float a[4] = {1, 2, 3, 0};
    float b[4] = {4, 5, 6, 0};
    float v[4];

    VU0_LQC2(4, rows, 0x00);
    VU0_LQC2(5, rows, 0x10);
    VU0_LQC2(6, rows, 0x20);
    VU0_LQC2(7, rows, 0x30);
    VU0_LQC2(8, point, 0);
    VU0_VMULAX_XYZW(4, 8);
    VU0_VMADDAY_XYZW(5, 8);
    VU0_VMADDZ_XYZW(9, 6, 8);
    VU0_SQC2(9, v, 0);
    CHECK_FLOATS(v, 53, 62, 71, 80); /* x: 1*2 + 5*3 + 9*4 */
    VU0_VMADDAZ_XYZW(6, 8);
    VU0_VMADDW_XYZW(9, 7, 8);
    VU0_SQC2(9, v, 0);
    CHECK_FLOATS(v, 118, 132, 146, 160); /* x: 53 + 13*5 */
    VU0_VMADDW_XYZW(9, 7, 0);
    VU0_SQC2(9, v, 0);
    CHECK_FLOATS(v, 66, 76, 86, 96); /* $vf0.w is 1: 53 + 13 */

    VU0_LQC2(1, x, 0);
    VU0_LQC2(2, y, 0);
    VU0_VSUB_XYZW(3, 0, 0);
    VU0_VOPMULA_XYZ(1, 2);
    VU0_VOPMSUB_XYZ(3, 2, 1);
    VU0_SQC2(3, v, 0);
    CHECK_FLOATS(v, 0, 0, 1, 0); /* x cross y is z, and w stays */
    VU0_LQC2(1, a, 0);
    VU0_LQC2(2, b, 0);
    VU0_VOPMULA_XYZ(1, 2);
    VU0_VOPMSUB_XYZ(3, 2, 1);
    VU0_SQC2(3, v, 0);
    CHECK_FLOATS(v, -3, 6, -3, 0);
}

static void test_madd_cuts_off_the_product(void) {
    /* (1 + 2^-23)^2 is 1 + 2^-22 + 2^-46. The product loses 2^-46, so adding -(1 + 2^-22) leaves nothing. */
    unsigned int a[4] = {0x3F800001u, 0x3F800001u, 0, 0};
    unsigned int minus[4] = {0xBF800002u, 0xBF800002u, 0, 0};
    unsigned int v[4];
    VU0_LQC2(1, a, 0);
    VU0_LQC2(2, minus, 0);
    VU0_LOAD_SCALAR(3, 1.0f);
    VU0_VMULAX_XYZW(2, 3);
    VU0_VMADDAY_XYZW(1, 1);
    VU0_VMADDZ_XYZW(4, 0, 0);
    VU0_SQC2(4, v, 0);
    CHECK_WORDS(v, 0, 0, 0, 0);
}

static void test_q(void) {
    float a[4] = {4, 3, 12, 2};
    float v[4];
    float zero[4] = {0, 0, 0, 5};

    VU0_LQC2(1, a, 0);
    VU0_VDIV_W_X(0, 1); /* 1 / 4 */
    VU0_VWAITQ();
    VU0_VMULQ_XYZW(2, 1);
    VU0_SQC2(2, v, 0);
    CHECK_FLOATS(v, 1, 0.75f, 3, 0.5f);
    VU0_VDIV_W_W(0, 1); /* 1 / 2 */
    VU0_VMULQ_XYZ(2, 1);
    VU0_SQC2(2, v, 0);
    CHECK_FLOATS(v, 2, 1.5f, 6, 0.5f);
    VU0_VSQRT_Q(1, 0); /* sqrt(4) */
    VU0_VADDQ_X(2, 1);
    VU0_SQC2(2, v, 0);
    CHECK_FLOATS(v, 6, 1.5f, 6, 0.5f);
    VU0_VMOVE_XYZW(4, 1);
    VU0_VSQRT_Q_VF4X();
    VU0_VADDQ_X(2, 0);
    VU0_SQC2(2, v, 0);
    CHECK_FLOATS(v, 2, 1.5f, 6, 0.5f);
    VU0_VMR32_XYZW(5, 1);
    VU0_VMR32_XYZW(5, 5);
    VU0_VMR32_XYZW(5, 5);
    VU0_VMUL_XYZ(5, 5, 5); /* x is 2 * 2 */
    VU0_VSQRT_Q_VF5X();
    VU0_VNOP();
    VU0_VADDQ_X(2, 0);
    VU0_SQC2(2, v, 0);
    CHECK_FLOATS(v, 2, 1.5f, 6, 0.5f);

    /* Scaling a zero vector by 1 / 0 gives zero, not a NaN. */
    VU0_LQC2(3, zero, 0);
    VU0_VDIV_W_X(0, 3);
    VU0_VMULQ_XYZ(3, 3);
    VU0_SQC2(3, v, 0);
    CHECK_FLOATS(v, 0, 0, 0, 5);
}

static void test_compare_convert_and_clip(void) {
    float a[4] = {1, -2, 3, -4};
    float b[4] = {-1, 2, 3, -5};
    float fixed[4] = {1.5f, -1.03f, 100, 0.99f};
    float outside[4] = {3, -3, 2, -2};
    float inside[4] = {1, 1, -1, 1};
    float v[4];
    int flags;

    VU0_LQC2(1, a, 0);
    VU0_LQC2(2, b, 0);
    VU0_VMINI_XYZW(3, 1, 2);
    VU0_SQC2(3, v, 0);
    CHECK_FLOATS(v, -1, -2, 3, -5);
    VU0_VMAX_XYZW(3, 1, 2);
    VU0_SQC2(3, v, 0);
    CHECK_FLOATS(v, 1, 2, 3, -4);

    VU0_LQC2(1, fixed, 0);
    VU0_VFTOI4_XYZW(2, 1);
    VU0_SQC2(2, v, 0);
    CHECK_WORDS(v, 24, (unsigned int)-16, 1600, 15);
    VU0_VFTOI0_ZW(2, 1);
    VU0_SQC2(2, v, 0);
    CHECK_WORDS(v, 24, (unsigned int)-16, 100, 0);

    /* vitof0: integers back to floats, cutting off bits that don't fit. */
    {
        unsigned int integers[4] = {5, (unsigned int)-2, 0x01FFFFFFu, 0x80000000u};
        VU0_LQC2(1, integers, 0);
        ps2_vu0_from_int(PS2_VU0_XYZW, 2, 1);
        VU0_SQC2(2, v, 0);
        CHECK(ps2_float_bits(v[0]), 0x40A00000u); /* 5 */
        CHECK(ps2_float_bits(v[1]), 0xC0000000u); /* -2 */
        CHECK(ps2_float_bits(v[2]), 0x4BFFFFFFu); /* 25 bits: the last one is cut off */
        CHECK(ps2_float_bits(v[3]), 0xCF000000u); /* 0x80000000 */
        integers[0] = 0;
        integers[1] = 1;
        VU0_LQC2(1, integers, 0);
        VU0_LQC2(3, v, 0);
        ps2_vu0_from_int(PS2_VU0_XYZ, 3, 1);
        VU0_SQC2(3, v, 0);
        CHECK(ps2_float_bits(v[0]), 0);
        CHECK(ps2_float_bits(v[1]), ONE);
        CHECK(ps2_float_bits(v[3]), 0xCF000000u); /* w keeps its value */
    }

    /* +x is bit 0 and -y bit 3. z equals |w|, which is inside. */
    VU0_LQC2(12, outside, 0);
    VU0_VCLIPW_XYZ_VF12();
    VU0_CFC2_NI(flags, 18);
    CHECK((unsigned int)flags & 0x3F, 0x09);
    VU0_LQC2(12, inside, 0);
    VU0_VCLIPW_XYZ_VF12();
    VU0_CFC2_NI(flags, 18);
    CHECK((unsigned int)flags & 0xFFF, 0x09 << 6);
    VU0_VCLIPW_XYZ_VF12();
    VU0_VCLIPW_XYZ_VF12();
    VU0_VCLIPW_XYZ_VF12();
    VU0_CFC2_NI(flags, 18);
    CHECK((unsigned int)flags, 0); /* only four results are kept */
    VU0_CFC2_NI(flags, 29);
    CHECK((unsigned int)flags, 0);
}

static void test_moving_values_out(void) {
    unsigned int v[4];
    float f;
    int bits;
    VU0_LOAD_SCALAR(7, -1.5f);
    VU0_SQC2(7, v, 0);
    CHECK_WORDS(v, 0xBFC00000u, 0xFFFFFFFFu, 0, 0);
    VU0_QMFC2_NI(bits, 7);
    CHECK((unsigned int)bits, 0xBFC00000u);
    VU0_QMFC2_NI_F(bits, 7);
    VU0_MTC1(f, bits);
    CHECK(ps2_float_bits(f), 0xBFC00000u);
}

int main(void) {
    test_add();
    test_multiply_and_divide();
    test_square_root();
    test_compare_and_convert();
    test_fpu();
    test_load_and_store();
    test_arithmetic();
    test_memory_helpers();
    test_matrix_and_cross_product();
    test_madd_cuts_off_the_product();
    test_q();
    test_compare_convert_and_clip();
    test_moving_values_out();
    if (failures) {
        printf("%d checks failed\n", failures);
        return 1;
    }
    printf("All checks passed\n");
    return 0;
}
