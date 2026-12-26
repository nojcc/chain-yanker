// Checks the VU0 math library: the decompilation's functions, built with the
// port's vu0.h, and the port's own versions of the others. Expected values are
// worked out by hand.
#include "bindings/vu0.h"

#include <cmath>
#include <cstdio>
#include <cstring>

#include "ps2host/rounding.h"

typedef float Vector[4];
typedef float Matrix[4][4];

static int sFailures;

static void Check(int line, const float* actual, const float* expected, int count, float tolerance) {
    for (int i = 0; i < count; i++) {
        if (!(std::fabs(actual[i] - expected[i]) <= tolerance)) {
            std::printf("line %d: value %d is %.9g, expected %.9g\n", line, i, actual[i], expected[i]);
            sFailures++;
        }
    }
}

#define CHECK_VECTOR(actual, ...)                                                                                      \
    do {                                                                                                               \
        const Vector expected = __VA_ARGS__;                                                                           \
        Check(__LINE__, actual, expected, 4, 0.0f);                                                                    \
    } while (0)
#define CHECK_MATRIX_NEAR(actual, tolerance, ...)                                                                      \
    do {                                                                                                               \
        const Matrix expected = __VA_ARGS__;                                                                           \
        Check(__LINE__, actual[0], expected[0], 16, tolerance);                                                        \
    } while (0)
#define CHECK_MATRIX(actual, ...) CHECK_MATRIX_NEAR(actual, 0.0f, __VA_ARGS__)

static const float kHalfPi = 1.57079637f;

static Matrix sCounting = {{1, 2, 3, 4}, {5, 6, 7, 8}, {9, 10, 11, 12}, {13, 14, 15, 16}};
static Matrix sIdentity = {{1, 0, 0, 0}, {0, 1, 0, 0}, {0, 0, 1, 0}, {0, 0, 0, 1}};

static void TestVectors() {
    Vector a = {1, 2, 3, 4};
    Vector b = {4, 5, 6, 8};
    Vector out;

    sceVu0AddVector(out, a, b);
    CHECK_VECTOR(out, {5, 7, 9, 12});
    sceVu0SubVector(out, a, b);
    CHECK_VECTOR(out, {-3, -3, -3, -4});
    sceVu0MulVector(out, a, b);
    CHECK_VECTOR(out, {4, 10, 18, 32});
    sceVu0ScaleVector(out, a, -2.0f);
    CHECK_VECTOR(out, {-2, -4, -6, -8});
    sceVu0ScaleVectorXYZ(out, a, -2.0f); // w is copied
    CHECK_VECTOR(out, {-2, -4, -6, 4});
    sceVu0DivVector(out, a, 2.0f);
    CHECK_VECTOR(out, {0.5f, 1, 1.5f, 2});
    sceVu0CopyVector(out, a);
    CHECK_VECTOR(out, {1, 2, 3, 4});

    // (2*6 - 3*5, 3*4 - 1*6, 1*5 - 2*4)
    sceVu0OuterProduct(out, a, b);
    CHECK_VECTOR(out, {-3, 6, -3, 0});
    // 1*4 + 2*5 + 3*6, without w
    const float dot = sceVu0InnerProduct(a, b);
    const float expected = 32;
    Check(__LINE__, &dot, &expected, 1, 0.0f);

    Vector down = {0, -8, 0, 9};
    sceVu0Normalize(out, down);
    CHECK_VECTOR(out, {0, -1, 0, 0});
    Vector slanted = {2, 4, 4, 9}; // its length is 6
    sceVu0Normalize(out, slanted);
    const Vector unit = {1 / 3.0f, 2 / 3.0f, 2 / 3.0f, 0};
    Check(__LINE__, out, unit, 4, 2e-7f);

    Vector fractions = {1.5f, -1.0f, 100.03125f, 0.96875f};
    int fixed[4];
    const int expectedFixed[4] = {24, -16, 1600, 15}; // times 16, cut off
    sceVu0FTOI4Vector(fixed, fractions);
    if (std::memcmp(fixed, expectedFixed, sizeof(fixed)) != 0) {
        std::printf("sceVu0FTOI4Vector: %d %d %d %d\n", fixed[0], fixed[1], fixed[2], fixed[3]);
        sFailures++;
    }
}

static void TestMatrices() {
    Matrix out;
    Vector v = {1, 2, 3, 4};
    Vector result;

    sceVu0UnitMatrix(out);
    CHECK_MATRIX(out, {{1, 0, 0, 0}, {0, 1, 0, 0}, {0, 0, 1, 0}, {0, 0, 0, 1}});
    func_0030A548(out, sCounting);
    CHECK_MATRIX(out, {{1, 2, 3, 4}, {5, 6, 7, 8}, {9, 10, 11, 12}, {13, 14, 15, 16}});

    // 1 * row 0 + 2 * row 1 + 3 * row 2 + 4 * row 3
    sceVu0ApplyMatrix(result, sCounting, v);
    CHECK_VECTOR(result, {90, 100, 110, 120});

    // Each row of the second matrix goes through the first one.
    Matrix second = {{1, 0, 0, 0}, {0, 2, 0, 0}, {1, 1, 0, 0}, {0, 0, 0, 1}};
    sceVu0MulMatrix(out, sCounting, second);
    CHECK_MATRIX(out, {{1, 2, 3, 4}, {10, 12, 14, 16}, {6, 8, 10, 12}, {13, 14, 15, 16}});
    sceVu0MulMatrix(second, sCounting, second); // in place
    CHECK_MATRIX(second, {{1, 2, 3, 4}, {10, 12, 14, 16}, {6, 8, 10, 12}, {13, 14, 15, 16}});

    sceVu0TransposeMatrix(out, sCounting);
    CHECK_MATRIX(out, {{1, 5, 9, 13}, {2, 6, 10, 14}, {3, 7, 11, 15}, {4, 8, 12, 16}});
    sceVu0TransposeMatrix(out, out);
    CHECK_MATRIX(out, {{1, 2, 3, 4}, {5, 6, 7, 8}, {9, 10, 11, 12}, {13, 14, 15, 16}});

    // A quarter turn about z, then a move by (2, 3, 4). Undone, (2, 3, 4) goes
    // back to the origin, so the inverse moves by -(3, -2, 4).
    Matrix moved = {{0, 1, 0, 0}, {-1, 0, 0, 0}, {0, 0, 1, 0}, {2, 3, 4, 1}};
    sceVu0InversMatrix(out, moved);
    CHECK_MATRIX(out, {{0, -1, 0, 0}, {1, 0, 0, 0}, {0, 0, 1, 0}, {-3, 2, -4, 1}});
    sceVu0InversMatrix(moved, moved);
    CHECK_MATRIX(moved, {{0, -1, 0, 0}, {1, 0, 0, 0}, {0, 0, 1, 0}, {-3, 2, -4, 1}});
}

static void TestRotations() {
    Matrix out;

    // No turn is exact, and so is a quarter turn: its cosine is sin(0).
    func_0030A650(out, sCounting, 0.0f);
    CHECK_MATRIX(out, {{1, 2, 3, 4}, {5, 6, 7, 8}, {9, 10, 11, 12}, {13, 14, 15, 16}});
    func_0030A650(out, sIdentity, kHalfPi);
    CHECK_MATRIX(out, {{0, 1, 0, 0}, {-1, 0, 0, 0}, {0, 0, 1, 0}, {0, 0, 0, 1}});
    func_0030A650(out, sIdentity, -kHalfPi);
    CHECK_MATRIX(out, {{0, -1, 0, 0}, {1, 0, 0, 0}, {0, 0, 1, 0}, {0, 0, 0, 1}});
    func_0030A700(out, sIdentity, kHalfPi);
    CHECK_MATRIX(out, {{1, 0, 0, 0}, {0, 0, 1, 0}, {0, -1, 0, 0}, {0, 0, 0, 1}});
    sceVu0RotMatrixY(out, sIdentity, kHalfPi);
    CHECK_MATRIX(out, {{0, 0, -1, 0}, {0, 1, 0, 0}, {1, 0, 0, 0}, {0, 0, 0, 1}});

    // 30 degrees: the sine is 1/2 and the cosine is sqrt(3)/2.
    const float c = 0.866025404f;
    func_0030A650(out, sIdentity, 0.523598776f);
    CHECK_MATRIX_NEAR(out, 1e-6f, {{c, 0.5f, 0, 0}, {-0.5f, c, 0, 0}, {0, 0, 1, 0}, {0, 0, 0, 1}});
    // 150 degrees, the other way
    func_0030A650(out, sIdentity, -2.61799388f);
    CHECK_MATRIX_NEAR(out, 1e-6f, {{-c, -0.5f, 0, 0}, {0.5f, -c, 0, 0}, {0, 0, 1, 0}, {0, 0, 0, 1}});

    // Quarter turns about z, then y, then x: x goes to y, stays, then goes to z;
    // y goes to -x, then z, then -y; z stays, goes to x, then stays.
    Vector angles = {kHalfPi, kHalfPi, kHalfPi, 0};
    sceVu0RotMatrix(out, sIdentity, angles);
    CHECK_MATRIX(out, {{0, 0, 1, 0}, {0, -1, 0, 0}, {1, 0, 0, 0}, {0, 0, 0, 1}});
}

static void TestCamera() {
    Matrix out;
    Vector position = {1, 2, 3, 0};
    Vector forward = {0, 0, 2, 0};
    Vector up = {0, 1, 0, 0};

    // Looking along z with y up, the view only moves by -position.
    sceVu0CameraMatrix(out, position, forward, up);
    CHECK_MATRIX(out, {{1, 0, 0, 0}, {0, 1, 0, 0}, {0, 0, 1, 0}, {-1, -2, -3, 1}});

    // Each row is a light's direction, reversed and with length 1, then the
    // matrix is transposed.
    Vector lights[3] = {{0, 0, 2, 0}, {-4, 0, 0, 0}, {0, 8, 0, 0}};
    sceVu0NormalLightMatrix(out, lights[0], lights[1], lights[2]);
    CHECK_MATRIX(out, {{0, 1, 0, 0}, {0, 0, -1, 0}, {-1, 0, 0, 0}, {0, 0, 0, 1}});

    // Screen distance 2, scale (3, 4), center (5, 6), z from 10 at near 1 to 20
    // at far 2: z scale = 2 * 1 * (20 - 10) / (2 - 1), offset = (-20 + 20) / 1.
    func_0030AA40(out, 2, 3, 4, 5, 6, 10, 20, 1, 2);
    CHECK_MATRIX(out, {{6, 0, 0, 0}, {0, 8, 0, 0}, {5, 6, 0, 1}, {0, 0, 20, 0}});

    // From 1 at near 1 to 5 at far 4: z scale = 4 * 1 * (5 - 1) / (4 - 1) = 16 / 3, offset = (-5 + 4) / 3.
    // The game's code calls it with the PS2's rounding, which cuts off both.
    const float nearest[] = {0x1.555556p+2f, -0x1.555556p-2f}, cutOff[] = {0x1.555554p+2f, -0x1.555554p-2f};
    func_0030AA40(out, 1, 1, 1, 0, 0, 1, 5, 1, 4);
    CHECK_MATRIX(out, {{1, 0, 0, 0}, {0, 1, 0, 0}, {0, 0, nearest[1], 1}, {0, 0, nearest[0], 0}});
    {
        const Ps2Host::ConsoleRounding rounding;
        func_0030AA40(out, 1, 1, 1, 0, 0, 1, 5, 1, 4);
    }
    CHECK_MATRIX(out, {{1, 0, 0, 0}, {0, 1, 0, 0}, {0, 0, cutOff[1], 1}, {0, 0, cutOff[0], 0}});

    // (1, 2, 3, 1) moves to (4, 8, 16, 2) and is divided by 2. In 1/16 units
    // that's (32, 64, 128, 32); w isn't divided.
    Matrix perspective = {{1, 0, 0, 0}, {0, 2, 0, 0}, {0, 0, 4, 0}, {3, 4, 4, 2}};
    Vector point = {1, 2, 3, 1};
    int packed[4];
    const int fixed[4] = {32, 64, 128, 32};
    sceVu0RotTransPers(packed, perspective, point, 0);
    if (std::memcmp(packed, fixed, sizeof(packed)) != 0) {
        std::printf("sceVu0RotTransPers: %d %d %d %d\n", packed[0], packed[1], packed[2], packed[3]);
        sFailures++;
    }
    const int whole[4] = {32, 64, 8, 2}; // z and w as whole numbers
    sceVu0RotTransPers(packed, perspective, point, 1);
    if (std::memcmp(packed, whole, sizeof(packed)) != 0) {
        std::printf("sceVu0RotTransPers: %d %d %d %d\n", packed[0], packed[1], packed[2], packed[3]);
        sFailures++;
    }
}

int main() {
    TestVectors();
    TestMatrices();
    TestRotations();
    TestCamera();
    func_0030ABD8();
    if (sFailures == 0) {
        std::puts("ok");
    }
    return sFailures == 0 ? 0 : 1;
}
