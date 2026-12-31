#include "ps2/vu0.h"

#include "ps2/float.h"

#include <string.h>

#if defined(_MSC_VER)
#define THREAD_LOCAL __declspec(thread)
#else
#define THREAD_LOCAL _Thread_local
#endif

#define ONE 0x3F800000u
#define CLIP_FLAGS_MASK 0xFFFFFFu

enum { X, Y, Z, W, FIELDS };

typedef unsigned int Vector[FIELDS];

/* Register 0 always holds (0, 0, 0, 1). The accumulator comes after the others. */
static THREAD_LOCAL Vector registers[PS2_VU0_ACC + 1] = {{0, 0, 0, ONE}};
static THREAD_LOCAL unsigned int q;
static THREAD_LOCAL unsigned int clip_flags;

static void write_fields(int fields, int target, const Vector value) {
    int i;
    if (target == 0) {
        return;
    }
    for (i = X; i <= W; i++) {
        if (fields >> i & 1) {
            registers[target][i] = value[i];
        }
    }
}

/* The second operand for one field. */
static unsigned int operand_for(int field, int reg, int operand) {
    if (operand == PS2_VU0_FROM_Q) {
        return q;
    }
    return registers[reg][operand == PS2_VU0_EACH_FIELD ? field : operand];
}

void ps2_vu0_load(int reg, const void* source) {
    Vector value;
    memcpy(value, source, sizeof value);
    write_fields(PS2_VU0_XYZW, reg, value);
}

void ps2_vu0_store(int reg, void* target) {
    memcpy(target, registers[reg], sizeof(Vector));
}

void ps2_vu0_set_scalar(int reg, float number) {
    Vector value = {0, 0, 0, 0};
    value[X] = ps2_float_bits(number);
    value[Y] = value[X] & PS2_FLOAT_SIGN ? 0xFFFFFFFFu : 0;
    write_fields(PS2_VU0_XYZW, reg, value);
}

int ps2_vu0_get_x(int reg) {
    int value;
    memcpy(&value, &registers[reg][X], sizeof value);
    return value;
}

void ps2_vu0_add(int fields, int target, int first, int second, int operand) {
    Vector result;
    int i;
    for (i = X; i <= W; i++) {
        result[i] = ps2_float_add(registers[first][i], operand_for(i, second, operand));
    }
    write_fields(fields, target, result);
}

void ps2_vu0_sub(int fields, int target, int first, int second, int operand) {
    Vector result;
    int i;
    for (i = X; i <= W; i++) {
        result[i] = ps2_float_sub(registers[first][i], operand_for(i, second, operand));
    }
    write_fields(fields, target, result);
}

void ps2_vu0_mul(int fields, int target, int first, int second, int operand) {
    Vector result;
    int i;
    for (i = X; i <= W; i++) {
        result[i] = ps2_float_mul(registers[first][i], operand_for(i, second, operand));
    }
    write_fields(fields, target, result);
}

void ps2_vu0_madd(int fields, int target, int first, int second, int operand) {
    Vector result;
    int i;
    for (i = X; i <= W; i++) {
        unsigned int product = ps2_float_mul(registers[first][i], operand_for(i, second, operand));
        result[i] = ps2_float_add(registers[PS2_VU0_ACC][i], product);
    }
    write_fields(fields, target, result);
}

static void outer_products(Vector result, int first, int second) {
    const unsigned int* a = registers[first];
    const unsigned int* b = registers[second];
    result[X] = ps2_float_mul(a[Y], b[Z]);
    result[Y] = ps2_float_mul(a[Z], b[X]);
    result[Z] = ps2_float_mul(a[X], b[Y]);
    result[W] = 0;
}

void ps2_vu0_opmula(int first, int second) {
    Vector result;
    outer_products(result, first, second);
    write_fields(PS2_VU0_XYZ, PS2_VU0_ACC, result);
}

void ps2_vu0_opmsub(int target, int first, int second) {
    Vector result;
    int i;
    outer_products(result, first, second);
    for (i = X; i <= Z; i++) {
        result[i] = ps2_float_sub(registers[PS2_VU0_ACC][i], result[i]);
    }
    write_fields(PS2_VU0_XYZ, target, result);
}

void ps2_vu0_max(int fields, int target, int first, int second) {
    Vector result;
    int i;
    for (i = X; i <= W; i++) {
        result[i] = ps2_float_max(registers[first][i], registers[second][i]);
    }
    write_fields(fields, target, result);
}

void ps2_vu0_min(int fields, int target, int first, int second) {
    Vector result;
    int i;
    for (i = X; i <= W; i++) {
        result[i] = ps2_float_min(registers[first][i], registers[second][i]);
    }
    write_fields(fields, target, result);
}

void ps2_vu0_to_fixed(int fields, int target, int source, int fraction_bits) {
    Vector result;
    int i;
    for (i = X; i <= W; i++) {
        result[i] = ps2_float_to_fixed(registers[source][i], fraction_bits);
    }
    write_fields(fields, target, result);
}

void ps2_vu0_from_int(int fields, int target, int source) {
    Vector result;
    int i;
    for (i = X; i <= W; i++) {
        unsigned int integer = registers[source][i];
        result[i] = ps2_float_bits(ps2_fpu_from_int_bits(ps2_float_from_bits(integer)));
    }
    write_fields(fields, target, result);
}

void ps2_vu0_move(int fields, int target, int source) {
    Vector result;
    memcpy(result, registers[source], sizeof result);
    write_fields(fields, target, result);
}

void ps2_vu0_rotate(int fields, int target, int source) {
    Vector result;
    int i;
    for (i = X; i <= W; i++) {
        result[i] = registers[source][(i + 1) % FIELDS];
    }
    write_fields(fields, target, result);
}

void ps2_vu0_div(int numerator, int numerator_field, int denominator, int denominator_field) {
    q = ps2_float_div(registers[numerator][numerator_field], registers[denominator][denominator_field]);
}

void ps2_vu0_sqrt(int source, int field) {
    q = ps2_float_sqrt(registers[source][field]);
}

void ps2_vu0_clip(int source, int limit) {
    /* A denormal counts as zero, and nothing is larger than the largest number:
     * adding zero applies both rules. */
    unsigned int bound = ps2_float_add(registers[limit][W] & ~PS2_FLOAT_SIGN, 0);
    unsigned int flags = 0;
    int i;
    for (i = X; i <= Z; i++) {
        unsigned int value = ps2_float_add(registers[source][i], 0);
        if ((value & ~PS2_FLOAT_SIGN) > bound) {
            flags |= (value & PS2_FLOAT_SIGN ? 2u : 1u) << 2 * i;
        }
    }
    clip_flags = (clip_flags << 6 | flags) & CLIP_FLAGS_MASK;
}

int ps2_vu0_control_18(void) {
    return (int)clip_flags;
}

int ps2_vu0_control_29(void) {
    return 0;
}

void ps2_vu0_add_xyz(void* target, const void* a, const void* b) {
    ps2_vu0_load(4, a);
    ps2_vu0_load(5, b);
    ps2_vu0_add(PS2_VU0_XYZ, 4, 4, 5, PS2_VU0_EACH_FIELD);
    ps2_vu0_store(4, target);
}

void ps2_vu0_sub_xyz(void* target, const void* a, const void* b) {
    ps2_vu0_load(4, a);
    ps2_vu0_load(5, b);
    ps2_vu0_sub(PS2_VU0_XYZ, 4, 4, 5, PS2_VU0_EACH_FIELD);
    ps2_vu0_store(4, target);
}

void ps2_vu0_add_xyz_in_place(void* vector, const void* b) {
    ps2_vu0_add_xyz(vector, vector, b);
}

void ps2_vu0_sub_xyz_in_place(void* vector, const void* b) {
    ps2_vu0_sub_xyz(vector, vector, b);
}

void ps2_vu0_zero_sub_xyz(void* target, const void* a, const void* b) {
    ps2_vu0_store(0, target);
    ps2_vu0_sub_xyz(target, a, b);
}

void ps2_vu0_scale_xyz(void* vector, float factor) {
    ps2_vu0_load(4, vector);
    ps2_vu0_set_scalar(5, factor);
    ps2_vu0_mul(PS2_VU0_XYZ, 4, 4, 5, PS2_VU0_FROM_X);
    ps2_vu0_store(4, vector);
}

void ps2_vu0_add_scalar_xyz(void* vector, float value) {
    ps2_vu0_load(4, vector);
    ps2_vu0_set_scalar(5, value);
    ps2_vu0_add(PS2_VU0_XYZ, 4, 4, 5, PS2_VU0_FROM_X);
    ps2_vu0_store(4, vector);
}
