/* PlayStation 2 single-precision arithmetic, for the FPU and the vector units.
 *
 * A PS2 float has the same bits as an IEEE 754 float, but different rules:
 *
 *   - There are no infinities or NaNs. Exponent 255 is one more ordinary
 *     exponent, a result that is too large becomes the largest number, and
 *     x / 0 is the largest number.
 *   - There are no denormals. Exponent 0 is zero, both as input and as result.
 *   - Results are cut off (rounded toward zero), never rounded to nearest.
 *   - Addition keeps one bit below the larger operand and drops the rest of the
 *     smaller one before it adds. Sony's rules don't mention this; it's how the
 *     hardware is known to behave.
 *
 * docs/vu0.md lists where the results can still differ from the hardware's.
 *
 * One rule is different here. The largest number is 0x7F7FFFFF, the largest
 * finite IEEE float, where the PS2 has 0x7FFFFFFF. The rest of the game is
 * compiled to native float code, which would read 0x7FFFFFFF as a NaN. For the
 * same reason an input with exponent 255, which native code can produce as an
 * infinity or a NaN, counts as the largest number with the same sign. Values of
 * 2^128 and up are the only ones affected.
 *
 * The functions take and return bits, because passing a signalling NaN pattern
 * around as a float can change it. They use integer arithmetic only, so the
 * results are the same with every compiler and on every processor.
 *
 * This header has to compile as C89 and C++98, and stays out of the way of game
 * code: every name starts with ps2_ or PS2_.
 */
#ifndef PS2_FLOAT_H
#define PS2_FLOAT_H

#ifdef __cplusplus
extern "C" {
#endif

#define PS2_FLOAT_SIGN 0x80000000u
#define PS2_FLOAT_MAX 0x7F7FFFFFu

unsigned int ps2_float_bits(float value);
float ps2_float_from_bits(unsigned int bits);

unsigned int ps2_float_add(unsigned int a, unsigned int b);
unsigned int ps2_float_sub(unsigned int a, unsigned int b);
unsigned int ps2_float_mul(unsigned int a, unsigned int b);

/* a / b. A zero divisor, even for 0 / 0, gives the largest number. */
unsigned int ps2_float_div(unsigned int a, unsigned int b);

/* The square root of |a|. */
unsigned int ps2_float_sqrt(unsigned int a);

/* The larger and the smaller of two numbers. They compare the bits and return
 * one of them unchanged, so -0 is smaller than +0. */
unsigned int ps2_float_max(unsigned int a, unsigned int b);
unsigned int ps2_float_min(unsigned int a, unsigned int b);

/* a * 2^fraction_bits as a 32-bit integer, cut off toward zero. A result out of
 * range becomes the nearest integer that fits. */
unsigned int ps2_float_to_fixed(unsigned int a, int fraction_bits);

/* The FPU's sqrt.s instruction: the root of |value|, except that -0 stays -0. */
float ps2_fpu_sqrt(float value);

/* The FPU's cvt.w.s instruction: a float whose bits are the integer. */
float ps2_fpu_to_int_bits(float value);

/* The FPU's cvt.s.w instruction: the integer whose bits a float has, as a number. */
float ps2_fpu_from_int_bits(float value);

/* The FPU's c.eq.s instruction: whether two numbers are the same. 0 and -0 are. */
int ps2_fpu_equal(float a, float b);

/* The FPU's c.lt.s instruction: whether a is less than b. 0 and -0 are equal, and
 * a denormal counts as zero. */
int ps2_fpu_less(float a, float b);

#ifdef __cplusplus
}
#endif

#endif
