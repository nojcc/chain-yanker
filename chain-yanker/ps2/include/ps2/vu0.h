/* The part of vector unit 0 (VU0) that game code uses directly, as COP2
 * instructions: 32 registers of four floats, the accumulator, the Q register
 * and the clipping flags.
 *
 * Values stay in the registers between calls, as on the PS2, and some game
 * functions rely on that: one loads a matrix that another one uses. Each thread
 * has its own registers.
 *
 * Instructions take effect immediately. On the PS2, Q and the clipping flags
 * arrive a few cycles late, and game code waits before it reads them.
 *
 * This header has to compile as C89 and C++98. See ps2/float.h for the rules of
 * the arithmetic.
 */
#ifndef PS2_VU0_H
#define PS2_VU0_H

#ifdef __cplusplus
extern "C" {
#endif

/* Which fields an instruction writes. */
#define PS2_VU0_X 1
#define PS2_VU0_Y 2
#define PS2_VU0_Z 4
#define PS2_VU0_W 8
#define PS2_VU0_XZ (PS2_VU0_X | PS2_VU0_Z)
#define PS2_VU0_ZW (PS2_VU0_Z | PS2_VU0_W)
#define PS2_VU0_XYZ (PS2_VU0_X | PS2_VU0_Y | PS2_VU0_Z)
#define PS2_VU0_XYZW (PS2_VU0_XYZ | PS2_VU0_W)

/* The accumulator, as a destination register. */
#define PS2_VU0_ACC 32

/* What the second operand is: the same field as the first, one field for all,
 * or the Q register. */
enum ps2_vu0_operand {
    PS2_VU0_FROM_X,
    PS2_VU0_FROM_Y,
    PS2_VU0_FROM_Z,
    PS2_VU0_FROM_W,
    PS2_VU0_EACH_FIELD,
    PS2_VU0_FROM_Q
};

/* lqc2 and sqc2. The address doesn't have to be aligned here. */
void ps2_vu0_load(int reg, const void* source);
void ps2_vu0_store(int reg, void* target);

/* mfc1 and qmtc2.ni: put a float in x. The PS2 moves the whole 128-bit general
 * register: y gets the sign extension, and z and w whatever the upper half held
 * before. Here they become 0. */
void ps2_vu0_set_scalar(int reg, float value);

/* qmfc2.ni into a 32-bit variable: the bits of x. */
int ps2_vu0_get_x(int reg);

/* vadd, vsub, vmul, vmadd and their broadcast, Q and accumulator forms.
 * vmadd is ACC + first * second, with the product cut off before the addition. */
void ps2_vu0_add(int fields, int target, int first, int second, int operand);
void ps2_vu0_sub(int fields, int target, int first, int second, int operand);
void ps2_vu0_mul(int fields, int target, int first, int second, int operand);
void ps2_vu0_madd(int fields, int target, int first, int second, int operand);

/* vopmula.xyz: ACC = (first.y * second.z, first.z * second.x, first.x * second.y).
 * vopmsub.xyz: target = ACC - the same products. */
void ps2_vu0_opmula(int first, int second);
void ps2_vu0_opmsub(int target, int first, int second);

void ps2_vu0_max(int fields, int target, int first, int second);
void ps2_vu0_min(int fields, int target, int first, int second);

/* vftoi0 and vftoi4: to integers with that many fraction bits. */
void ps2_vu0_to_fixed(int fields, int target, int source, int fraction_bits);

/* vitof0: whole numbers to floats, cutting off bits that don't fit. */
void ps2_vu0_from_int(int fields, int target, int source);

/* vmove, and vmr32: target = (source.y, source.z, source.w, source.x). */
void ps2_vu0_move(int fields, int target, int source);
void ps2_vu0_rotate(int fields, int target, int source);

/* vdiv and vsqrt, into Q. Fields are numbered 0 to 3 for x to w. */
void ps2_vu0_div(int numerator, int numerator_field, int denominator, int denominator_field);
void ps2_vu0_sqrt(int source, int field);

/* vclipw.xyz: compare source's x, y and z with |limit.w|. It shifts the flags of
 * earlier calls up by six bits and adds +x, -x, +y, -y, +z, -z from bit 0. */
void ps2_vu0_clip(int source, int limit);

/* cfc2 from $vi18, the clipping flags (24 bits). */
int ps2_vu0_control_18(void);

/* cfc2 from $vi29, the status of both vector units. No microprogram ever runs
 * on a second processor here, so both are always idle. */
int ps2_vu0_control_29(void);

/* Whole helpers that the game writes as one asm statement. They leave the same
 * values in $vf4 and $vf5, and work in the same order, so the operands may
 * overlap. */
void ps2_vu0_add_xyz(void* target, const void* a, const void* b);
void ps2_vu0_sub_xyz(void* target, const void* a, const void* b);
void ps2_vu0_add_xyz_in_place(void* vector, const void* b);
void ps2_vu0_sub_xyz_in_place(void* vector, const void* b);
void ps2_vu0_zero_sub_xyz(void* target, const void* a, const void* b);
void ps2_vu0_scale_xyz(void* vector, float factor);
void ps2_vu0_add_scalar_xyz(void* vector, float value);

#ifdef __cplusplus
}
#endif

#endif
