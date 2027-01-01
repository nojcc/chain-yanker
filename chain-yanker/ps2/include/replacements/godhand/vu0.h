/* Replaces godhand/vu0.h from the decompilation. The include path puts this
 * folder first, so game code that includes "godhand/vu0.h" gets this file.
 *
 * Each macro has the name and arguments it has in the decompilation, and does
 * what its instructions do. Register numbers are literals, as in the original.
 */
#ifndef GODHAND_VU0_H
#define GODHAND_VU0_H

#include "ps2/float.h"
#include "ps2/vu0.h"

/* Game code uses this type for a quadword. */
typedef struct {
    int w[4];
} vu0_q128_t;

#define VU0_AT_(base, off) ((void*)((char*)(base) + (off)))

/* Load and store. $vf0 holds (0, 0, 0, 1), so storing it sets w to 1.0. */
#define VU0_LQC2(reg, base, off) ps2_vu0_load(reg, VU0_AT_(base, off))
#define VU0_SQC2(reg, base, off) ps2_vu0_store(reg, VU0_AT_(base, off))
#define VU0_SQC2_MEM(reg, v, off) ps2_vu0_store(reg, VU0_AT_(v, off))
#define VU0_SQC2_VF0(base, off) ps2_vu0_store(0, VU0_AT_(base, off))
#define VU0_SQC2_VF0_MEM(v, off) ps2_vu0_store(0, VU0_AT_(v, off))
#define VU0_SQC2_VF0_AT(var) ps2_vu0_store(0, (void*)&(var))
#define VU0_LQC2_SQC2_MEM(reg, dst, src) (ps2_vu0_load(reg, (void*)(src)), ps2_vu0_store(reg, (void*)(dst)))

/* Helpers that load, compute and store through $vf4 and $vf5. */
#define VU0_VADD_XYZ_PTR(d, a, b) ps2_vu0_add_xyz((void*)(d), (void*)(a), (void*)(b))
#define VU0_VADD_XYZ_IP(v, off, b) ps2_vu0_add_xyz_in_place(VU0_AT_(v, off), (void*)(b))
#define VU0_VSUB_XYZ_IP(v, off, b) ps2_vu0_sub_xyz_in_place(VU0_AT_(v, off), (void*)(b))
#define VU0_VSUB_XYZ_MEM(v, off, a, b) ps2_vu0_sub_xyz(VU0_AT_(v, off), (void*)(a), (void*)(b))
#define VU0_ZERO_VSUB_XYZ_MEM(v, off, a, b) ps2_vu0_zero_sub_xyz(VU0_AT_(v, off), (void*)(a), (void*)(b))
#define VU0_ZERO_VSUB_XYZ_TO(v, off, a, b) ps2_vu0_zero_sub_xyz(VU0_AT_(v, off), (void*)(a), (void*)(b))
#define VU0_VSCALE_XYZ_MEM(v, off, f) ps2_vu0_scale_xyz(VU0_AT_(v, off), f)
#define VU0_VADDX_XYZ_MEM(v, off, f) ps2_vu0_add_scalar_xyz(VU0_AT_(v, off), f)

/* Add. */
#define VU0_VADD_XYZW(dst, s1, s2) ps2_vu0_add(PS2_VU0_XYZW, dst, s1, s2, PS2_VU0_EACH_FIELD)
#define VU0_VADD_XYZ(dst, s1, s2) ps2_vu0_add(PS2_VU0_XYZ, dst, s1, s2, PS2_VU0_EACH_FIELD)
#define VU0_VADD_W(dst, s1, s2) ps2_vu0_add(PS2_VU0_W, dst, s1, s2, PS2_VU0_EACH_FIELD)
#define VU0_VADDY_X(dst, s1) ps2_vu0_add(PS2_VU0_X, dst, s1, s1, PS2_VU0_FROM_Y)
#define VU0_VADDZ_X(dst, s1, s2) ps2_vu0_add(PS2_VU0_X, dst, s1, s2, PS2_VU0_FROM_Z)
#define VU0_VADDQ_X(dst, s1) ps2_vu0_add(PS2_VU0_X, dst, s1, 0, PS2_VU0_FROM_Q)

/* Subtract. */
#define VU0_VSUB_XYZW(dst, s1, s2) ps2_vu0_sub(PS2_VU0_XYZW, dst, s1, s2, PS2_VU0_EACH_FIELD)
#define VU0_VSUB_XYZ(dst, s1, s2) ps2_vu0_sub(PS2_VU0_XYZ, dst, s1, s2, PS2_VU0_EACH_FIELD)
#define VU0_VSUB_XZ(dst, s1, s2) ps2_vu0_sub(PS2_VU0_XZ, dst, s1, s2, PS2_VU0_EACH_FIELD)
#define VU0_VSUB_W(dst, s1, s2) ps2_vu0_sub(PS2_VU0_W, dst, s1, s2, PS2_VU0_EACH_FIELD)
#define VU0_VSUBX_XYZ(dst, s1, s2) ps2_vu0_sub(PS2_VU0_XYZ, dst, s1, s2, PS2_VU0_FROM_X)

/* Multiply. */
#define VU0_VMUL_XYZW(dst, s1, s2) ps2_vu0_mul(PS2_VU0_XYZW, dst, s1, s2, PS2_VU0_EACH_FIELD)
#define VU0_VMUL_XYZ(dst, s1, s2) ps2_vu0_mul(PS2_VU0_XYZ, dst, s1, s2, PS2_VU0_EACH_FIELD)
#define VU0_VMUL_XZ(dst, s1, s2) ps2_vu0_mul(PS2_VU0_XZ, dst, s1, s2, PS2_VU0_EACH_FIELD)
#define VU0_VMULX_XYZW(dst, s1, s2) ps2_vu0_mul(PS2_VU0_XYZW, dst, s1, s2, PS2_VU0_FROM_X)
#define VU0_VMULX_XYZ(dst, s1, s2) ps2_vu0_mul(PS2_VU0_XYZ, dst, s1, s2, PS2_VU0_FROM_X)
#define VU0_VMULQ_XYZW(dst, s1) ps2_vu0_mul(PS2_VU0_XYZW, dst, s1, 0, PS2_VU0_FROM_Q)
#define VU0_VMULQ_XYZ(dst, s1) ps2_vu0_mul(PS2_VU0_XYZ, dst, s1, 0, PS2_VU0_FROM_Q)

/* Multiply and add through the accumulator: a matrix times a vector. */
#define VU0_VMULAX_XYZW(s1, s2) ps2_vu0_mul(PS2_VU0_XYZW, PS2_VU0_ACC, s1, s2, PS2_VU0_FROM_X)
#define VU0_VMADDAY_XYZW(s1, s2) ps2_vu0_madd(PS2_VU0_XYZW, PS2_VU0_ACC, s1, s2, PS2_VU0_FROM_Y)
#define VU0_VMADDAZ_XYZW(s1, s2) ps2_vu0_madd(PS2_VU0_XYZW, PS2_VU0_ACC, s1, s2, PS2_VU0_FROM_Z)
#define VU0_VMADDZ_XYZW(dst, s1, s2) ps2_vu0_madd(PS2_VU0_XYZW, dst, s1, s2, PS2_VU0_FROM_Z)
#define VU0_VMADDW_XYZW(dst, s1, s2) ps2_vu0_madd(PS2_VU0_XYZW, dst, s1, s2, PS2_VU0_FROM_W)

/* The same on x alone: a polynomial, one step at a time. */
#define VU0_VADD_X(dst, s1, s2) ps2_vu0_add(PS2_VU0_X, dst, s1, s2, PS2_VU0_EACH_FIELD)
#define VU0_VSUB_X(dst, s1, s2) ps2_vu0_sub(PS2_VU0_X, dst, s1, s2, PS2_VU0_EACH_FIELD)
#define VU0_VMUL_X(dst, s1, s2) ps2_vu0_mul(PS2_VU0_X, dst, s1, s2, PS2_VU0_EACH_FIELD)
#define VU0_VMULAX_X(s1, s2) ps2_vu0_mul(PS2_VU0_X, PS2_VU0_ACC, s1, s2, PS2_VU0_FROM_X)
#define VU0_VMADDAX_X(s1, s2) ps2_vu0_madd(PS2_VU0_X, PS2_VU0_ACC, s1, s2, PS2_VU0_FROM_X)
#define VU0_VMADDAY_X(s1, s2) ps2_vu0_madd(PS2_VU0_X, PS2_VU0_ACC, s1, s2, PS2_VU0_FROM_Y)
#define VU0_VMADDAZ_X(s1, s2) ps2_vu0_madd(PS2_VU0_X, PS2_VU0_ACC, s1, s2, PS2_VU0_FROM_Z)
#define VU0_VMADDAW_X(s1, s2) ps2_vu0_madd(PS2_VU0_X, PS2_VU0_ACC, s1, s2, PS2_VU0_FROM_W)
#define VU0_VMADDW_X(dst, s1, s2) ps2_vu0_madd(PS2_VU0_X, dst, s1, s2, PS2_VU0_FROM_W)

/* Cross product, in two halves. */
#define VU0_VOPMULA_XYZ(s1, s2) ps2_vu0_opmula(s1, s2)
#define VU0_VOPMSUB_XYZ(dst, s1, s2) ps2_vu0_opmsub(dst, s1, s2)

/* Move, compare and convert. */
#define VU0_VMOVE_XYZW(dst, src) ps2_vu0_move(PS2_VU0_XYZW, dst, src)
#define VU0_VMR32_XYZW(dst, src) ps2_vu0_rotate(PS2_VU0_XYZW, dst, src)
#define VU0_VMINI_XYZW(dst, s1, s2) ps2_vu0_min(PS2_VU0_XYZW, dst, s1, s2)
#define VU0_VMAX_XYZW(dst, s1, s2) ps2_vu0_max(PS2_VU0_XYZW, dst, s1, s2)
#define VU0_VFTOI4_XYZW(dst, src) ps2_vu0_to_fixed(PS2_VU0_XYZW, dst, src, 4)
#define VU0_VFTOI0_ZW(dst, src) ps2_vu0_to_fixed(PS2_VU0_ZW, dst, src, 0)
#define VU0_VCLIPW_XYZ_VF12() ps2_vu0_clip(12, 12)

/* Divide and square root, into Q. Fields are 0 to 3 for x to w. */
#define VU0_VDIV_W_X(num, den) ps2_vu0_div(num, 3, den, 0)
#define VU0_VDIV_W_W(num, den) ps2_vu0_div(num, 3, den, 3)
#define VU0_VDIV_X_X(num, den) ps2_vu0_div(num, 0, den, 0)
#define VU0_VSQRT_Q(ft, ftf) ps2_vu0_sqrt(ft, ftf)
#define VU0_VSQRT_Q_VF4X() VU0_VSQRT_Q(4, 0)
#define VU0_VSQRT_Q_VF5X() VU0_VSQRT_Q(5, 0)

/* Instructions that only wait. */
#define VU0_VWAITQ() ((void)0)
#define VU0_VNOP() ((void)0)

/* Move values between VU0, integers and floats. */
#define VU0_LOAD_SCALAR(dst, fval) ps2_vu0_set_scalar(dst, fval)
#define VU0_QMFC2_NI(out, reg) ((void)((out) = ps2_vu0_get_x(reg)))
#define VU0_QMFC2_NI_F(out, reg) VU0_QMFC2_NI(out, reg)
#define VU0_MTC1(fout, gpr) ((void)((fout) = ps2_float_from_bits((unsigned int)(gpr))))
#define VU0_QMFC2_NI_MTC1(fout, reg) ((void)((fout) = ps2_float_from_bits((unsigned int)ps2_vu0_get_x(reg))))

/* Three vectors of a table in $vf4 to $vf6, and a float each in $vf7 and $vf8. */
#define VU0_MFC1_LQC2_QMTC2(tbl, f0, f1)                                                                               \
    (ps2_vu0_load(4, VU0_AT_(tbl, 0)), ps2_vu0_load(5, VU0_AT_(tbl, 0x10)), ps2_vu0_load(6, VU0_AT_(tbl, 0x20)),       \
     ps2_vu0_set_scalar(7, f0), ps2_vu0_set_scalar(8, f1))

/* Read a control register. A register without a function in ps2/vu0.h doesn't
 * compile. */
#define VU0_CFC2_NI(out, ireg) ((void)((out) = ps2_vu0_control_##ireg()))

#endif
