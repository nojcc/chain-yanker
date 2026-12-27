/* Turns that are made from two directions. The decompilation has these functions in C++, which the translator can't
 * read, so they're written again in C. */
#include "godhand/cObjBase.h"
#include "ps2/libc.h"

float capVu0Length(cVec* vector);
void func_0015A190(float* quaternion, void* matrix);
void Quaternion_SetCoordinateRotationZ(cVec* to, cVec* z, cVec* up);
void func_0015ABA0(cVec* to, cVec* nearX, cVec* z);

static void Copy(cVec* to, const cVec* from) {
    to->x = from->x;
    to->y = from->y;
    to->z = from->z;
}

static void Set(cVec* to, float x, float y, float z) {
    to->x = x;
    to->y = y;
    to->z = z;
}

static cVec UnitOf(cVec* vector) {
    const float length = capVu0Length(vector);
    cVec result = {0.0f, 0.0f, 0.0f, 1.0f};
    if (length > 0.0f) {
        const float part = 1.0f / length;
        Set(&result, vector->x * part, vector->y * part, vector->z * part);
        result.w = vector->w;
    }
    return result;
}

static cVec UnitAcross(const cVec* a, const cVec* b) {
    cVec across __attribute__((aligned(16)));
    Set(&across, a->y * b->z - a->z * b->y, a->z * b->x - a->x * b->z, a->x * b->y - a->y * b->x);
    across.w = 0.0f;
    return UnitOf(&across);
}

static void QuaternionOfAxes(cVec* to, const cVec* x, const cVec* y, const cVec* z) {
    float matrix[16] __attribute__((aligned(16)));
    memset(matrix, 0, sizeof(matrix));
    Copy((cVec*)&matrix[0], x);
    Copy((cVec*)&matrix[4], y);
    Copy((cVec*)&matrix[8], z);
    matrix[15] = 1.0f;
    func_0015A190(&to->x, matrix);
}

/* The turn that has z along one direction and y as near as it can be to another. */
void Quaternion_SetCoordinateRotationZ(cVec* to, cVec* z, cVec* up) {
    const cVec x = UnitAcross(up, z);
    const cVec y = UnitAcross(z, &x);
    QuaternionOfAxes(to, &x, &y, z);
}

/* The same with x as near as it can be. */
void func_0015ABA0(cVec* to, cVec* nearX, cVec* z) {
    const cVec y = UnitAcross(z, nearX);
    const cVec x = UnitAcross(&y, z);
    QuaternionOfAxes(to, &x, &y, z);
}
