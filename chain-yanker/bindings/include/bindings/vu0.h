#ifndef BINDINGS_VU0_H
#define BINDINGS_VU0_H

#include "bindings/stand_in.h"

PS2_BEGIN_DECLS

void sceVu0ApplyMatrix(void* v0, void* m0, void* v1);
PS2_UNCONFIRMED void sceVu0MulMatrix(void* dst, void* a, void* b);
void sceVu0OuterProduct(void* a0, void* a1, void* a2);
PS2_UNCONFIRMED float sceVu0InnerProduct(void* a0, void* a1);
void sceVu0Normalize(void* a0, void* a1);
PS2_UNCONFIRMED void sceVu0TransposeMatrix(void* a0, void* a1);
void sceVu0InversMatrix(void* m0, void* m1);
void sceVu0DivVector(void* v0, void* v1, float q);
void sceVu0AddVector(void* out, void* a, void* b);
void sceVu0SubVector(void* a0, void* a1, void* a2);
PS2_UNCONFIRMED void sceVu0MulVector(void* a0, void* a1, void* a2);
void sceVu0ScaleVector(void* a0, void* a1, float s);
void sceVu0CopyVector(void* v0, void* v1);
void func_0030A548(void* dst, void* src);
PS2_UNCONFIRMED void sceVu0FTOI4Vector(void* a0, void* a1);
void sceVu0UnitMatrix(void* m);
PS2_UNCONFIRMED void func_0030A650(void* a0, void* a1, float a2);
void func_0030A700(void* m0, void* m1, float rx);
void sceVu0RotMatrixY(void* m0, void* m1, float ry);
PS2_UNCONFIRMED void sceVu0RotMatrix(void* dst, void* src, void* ang);
void sceVu0CameraMatrix(void* out, void* p, void* zd, void* yd);
PS2_UNCONFIRMED void sceVu0NormalLightMatrix(void* dst, void* v1, void* v2, void* v3);
PS2_UNCONFIRMED void func_0030AA40(void* arg, float p1, float p2, float p3, float p4, float p5, float p6, float p7,
                                   float p8, float p9);
PS2_UNCONFIRMED void sceVu0RotTransPers(void* a0, void* a1, void* a2, int a3);
void sceVu0ScaleVectorXYZ(void* out, void* in, float s);
PS2_UNCONFIRMED void func_0030ABD8(void);

/* Only sceVu0CameraMatrix calls this. */
PS2_UNCONFIRMED void sceVu0TransMatrix(void* a0, void* a1, void* a2);

PS2_END_DECLS

#endif
