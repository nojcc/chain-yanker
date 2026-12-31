// Checks the translations of handwritten assembly, with made-up tables.
#include <cmath>
#include <cstdint>
#include <cstring>

#include <SDL3/SDL_main.h>

#include "game_memory.h"
#include "made_up_game.h"
#include "ps2/float.h"

extern "C" {
#include "game/handwritten.h"
}

static unsigned int Bits(float value) {
    return ps2_float_bits(value);
}

static float FromBits(unsigned int bits) {
    return ps2_float_from_bits(bits);
}

static void PutTable(unsigned int address, const unsigned int* words, int count) {
    std::memcpy(PointerTo(address), words, static_cast<size_t>(count) * 4);
}

static void TestAdjustTheta() {
    const float pi = FromBits(0x40490FDBu);
    CHECK(Bits(Adjust_theta(0.0f)) == 0);
    CHECK(Bits(Adjust_theta(FromBits(0x80000000u))) == 0x80000000u);
    CHECK(Bits(Adjust_theta(1.0f)) == Bits(1.0f));
    CHECK(Bits(Adjust_theta(-1.0f)) == Bits(-1.0f));
    /* pi * 1/pi is just under 1 with the PS2 multiply, so ±pi stay as they are. */
    CHECK(Bits(Adjust_theta(pi)) == Bits(pi));
    CHECK(Bits(Adjust_theta(-pi)) == Bits(-pi));
    CHECK(Bits(Adjust_theta(FromBits(0x40490FDCu))) == 0xC0490FDAu); /* just above pi */
    CHECK(Bits(Adjust_theta(FromBits(0xC0490FDCu))) == 0x40490FDAu); /* just below -pi */
    CHECK(std::fabs(Adjust_theta(pi + 0.25f) + pi - 0.25f) < 1e-5f);
    CHECK(std::fabs(Adjust_theta(-pi - 0.25f) - pi + 0.25f) < 1e-5f);
    CHECK(std::isfinite(Adjust_theta(FromBits(0x7F7FFFFFu))));
    CHECK(std::isfinite(Adjust_theta(FromBits(0xFF7FFFFFu))));
    /* Very large positive: conversion saturates at 0x7FFFFFFF, and adding 1 would
     * stop the PS2. Unsigned arithmetic wraps to 0x80000000, then the rest of
     * the steps run as usual. */
    const float big = 1.0e10f;
    CHECK(ps2_float_to_fixed(ps2_float_mul(Bits(big), 0x3EA2F983u), 0) == 0x7FFFFFFFu);
    const unsigned int wrapped = 0x80000000u;
    const float turns = ps2_fpu_from_int_bits(FromBits(wrapped));
    const unsigned int expected = ps2_float_sub(Bits(big), ps2_float_mul(Bits(turns), 0x40490FDBu));
    CHECK(Bits(Adjust_theta(big)) == expected);
    CHECK(std::isfinite(Adjust_theta(1.0e20f)));
}

static void TestAdjustThetaVec() {
    unsigned int table[12] = {
        0x3EA2F983u, 0x40490FDBu, 0, 0, /* 1/pi, pi */
        1, 1, 1, 0,                     /* add 1 on x, y, z when positive */
        0xFFFFFFFEu, 0xFFFFFFFEu, 0xFFFFFFFEu, 0xFFFFFFFFu, /* make x, y, z even */
    };
    float* angles = Make<float>(4);
    PutTable(0x3BF110u, table, 12);
    angles[0] = 1.0f;
    angles[1] = -1.0f;
    angles[2] = FromBits(0x40490FDBu);
    angles[3] = 7.0f;
    Adjust_theta_vec(angles);
    CHECK(Bits(angles[0]) == Bits(Adjust_theta(1.0f)));
    CHECK(Bits(angles[1]) == Bits(Adjust_theta(-1.0f)));
    CHECK(Bits(angles[2]) == Bits(Adjust_theta(FromBits(0x40490FDBu))));
    CHECK(Bits(angles[3]) == Bits(7.0f));
    angles[0] = 1.0e10f;
    angles[1] = -1.0f;
    angles[2] = 1.0f;
    Adjust_theta_vec(angles);
    CHECK(Bits(angles[0]) == Bits(Adjust_theta(1.0e10f)));
    CHECK(Bits(angles[3]) == Bits(7.0f));
}

static void TestSinCos() {
    unsigned int table[4] = {0, 0, 0, 0};
    PutTable(0x3BF140u, table, 4);
    CHECK(std::isfinite(capVu0Sin(0.0f)));
    CHECK(std::isfinite(capVu0Sin(FromBits(0x80000000u))));
    CHECK(std::isfinite(capVu0Sin(1.0f)));
    CHECK(std::isfinite(capVu0Sin(-1.0f)));
    CHECK(std::isfinite(capVu0Cos(0.0f)));
    CHECK(std::isfinite(capVu0Cos(FromBits(0x80000000u))));
    CHECK(Bits(capVu0Sin(0.0f)) == Bits(capVu0Sin(FromBits(0x80000000u))));
    CHECK(Bits(capVu0Cos(0.0f)) == Bits(capVu0Cos(FromBits(0x80000000u))));
    CHECK(capVu0Sin(1.0f) > 0.0f);
    CHECK(capVu0Sin(-1.0f) < 0.0f);
}

static unsigned int HalfToFloatBits(unsigned int half) {
    unsigned int v0 = half;
    unsigned int a3 = v0 << 14;
    unsigned int a0 = 0x1F800000u & a3;
    unsigned int a1 = 0x28000000u;
    unsigned int a2 = 0x7FFF0000u;
    a0 = a0 + a1;
    a2 = a2 >> 8;
    a2 = a2 & a3;
    a3 = a3 << 2;
    a2 = a2 | a0;
    a0 = 0x80000000u & a3;
    a3 = a2 | a0;
    return a3;
}

static void TestHalf() {
    const unsigned int samples[] = {0, 0x8000u, 0x3C00u, 0x7C00u, 0x0001u, 0x7FFFu, 0xFFFFu, 0x12345u};
    for (unsigned int sample : samples) {
        CHECK(Bits(func_00156508(sample)) == HalfToFloatBits(sample));
    }
}

int main(int, char**) {
    if (!StartPs2()) {
        return 1;
    }
    TestAdjustTheta();
    TestAdjustThetaVec();
    TestSinCos();
    TestHalf();
    return Finish();
}
