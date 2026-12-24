#include "libps2/vu0.h"

#include <stddef.h>

void sceVu0ApplyMatrix(void* v0, void* m0, void* v1) {
    STAND_IN(sceVu0ApplyMatrix);
}

void sceVu0MulMatrix(void* dst, void* a, void* b) {
    STAND_IN(sceVu0MulMatrix);
}

void sceVu0OuterProduct(void* a0, void* a1, void* a2) {
    STAND_IN(sceVu0OuterProduct);
}

float sceVu0InnerProduct(void* a0, void* a1) {
    STAND_IN(sceVu0InnerProduct);
    return 0.0f;
}

void sceVu0Normalize(void* a0, void* a1) {
    STAND_IN(sceVu0Normalize);
}

void sceVu0TransposeMatrix(void* a0, void* a1) {
    STAND_IN(sceVu0TransposeMatrix);
}

void sceVu0InversMatrix(void* m0, void* m1) {
    STAND_IN(sceVu0InversMatrix);
}

void sceVu0DivVector(void* v0, void* v1, float q) {
    STAND_IN(sceVu0DivVector);
}

void sceVu0AddVector(void* out, void* a, void* b) {
    STAND_IN(sceVu0AddVector);
}

void sceVu0SubVector(void* a0, void* a1, void* a2) {
    STAND_IN(sceVu0SubVector);
}

void sceVu0MulVector(void* a0, void* a1, void* a2) {
    STAND_IN(sceVu0MulVector);
}

void sceVu0ScaleVector(void* a0, void* a1, float s) {
    STAND_IN(sceVu0ScaleVector);
}

void sceVu0CopyVector(void* v0, void* v1) {
    STAND_IN(sceVu0CopyVector);
}

void func_0030A548(void* dst, void* src) {
    STAND_IN(func_0030A548);
}

void sceVu0FTOI4Vector(void* a0, void* a1) {
    STAND_IN(sceVu0FTOI4Vector);
}

void sceVu0UnitMatrix(void* m) {
    STAND_IN(sceVu0UnitMatrix);
}

void func_0030A650(void* a0, void* a1, float a2) {
    STAND_IN(func_0030A650);
}

void func_0030A700(void* m0, void* m1, float rx) {
    STAND_IN(func_0030A700);
}

void sceVu0RotMatrixY(void* m0, void* m1, float ry) {
    STAND_IN(sceVu0RotMatrixY);
}

void sceVu0RotMatrix(void* dst, void* src, void* ang) {
    STAND_IN(sceVu0RotMatrix);
}

void sceVu0CameraMatrix(void* out, void* p, void* zd, void* yd) {
    STAND_IN(sceVu0CameraMatrix);
}

void sceVu0NormalLightMatrix(void* dst, void* v1, void* v2, void* v3) {
    STAND_IN(sceVu0NormalLightMatrix);
}

void func_0030AA40(void* arg, float p1, float p2, float p3, float p4, float p5, float p6, float p7, float p8,
                   float p9) {
    STAND_IN(func_0030AA40);
}

void sceVu0RotTransPers(void* a0, void* a1, void* a2, int a3) {
    STAND_IN(sceVu0RotTransPers);
}

void sceVu0ScaleVectorXYZ(void* out, void* in, float s) {
    STAND_IN(sceVu0ScaleVectorXYZ);
}

void func_0030ABD8(void) {
    STAND_IN(func_0030ABD8);
}
