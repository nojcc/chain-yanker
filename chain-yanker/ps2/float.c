#include "ps2/float.h"

#include <stdint.h>
#include <string.h>

#define FRACTION 0x007FFFFFu
#define HIDDEN 0x00800000u
#define EXPONENT_BIAS 127

typedef char float_is_32_bits[sizeof(float) == 4 && sizeof(unsigned int) == 4 ? 1 : -1];

unsigned int ps2_float_bits(float value) {
    unsigned int bits;
    memcpy(&bits, &value, sizeof bits);
    return bits;
}

float ps2_float_from_bits(unsigned int bits) {
    float value;
    memcpy(&value, &bits, sizeof value);
    return value;
}

static int exponent_of(unsigned int bits) {
    return (int)(bits >> 23 & 0xFF);
}

/* Apply the input rules: no denormals, and nothing above the largest number. */
static unsigned int clean(unsigned int bits) {
    unsigned int sign = bits & PS2_FLOAT_SIGN;
    if (exponent_of(bits) == 0) {
        return sign;
    }
    if (exponent_of(bits) == 255) {
        return sign | PS2_FLOAT_MAX;
    }
    return bits;
}

static unsigned int mantissa_of(unsigned int bits) {
    return (bits & FRACTION) | HIDDEN;
}

/* Build a result from a 24-bit mantissa that has its top bit set. */
static unsigned int pack(unsigned int sign, int exponent, unsigned int mantissa) {
    if (exponent >= 255) {
        return sign | PS2_FLOAT_MAX;
    }
    if (exponent <= 0) {
        return sign;
    }
    return sign | (unsigned int)exponent << 23 | (mantissa & FRACTION);
}

unsigned int ps2_float_add(unsigned int a, unsigned int b) {
    unsigned int large = clean(a);
    unsigned int small = clean(b);
    unsigned int sign, sum, addend;
    int exponent, distance;

    if ((large & ~PS2_FLOAT_SIGN) < (small & ~PS2_FLOAT_SIGN)) {
        unsigned int swap = large;
        large = small;
        small = swap;
    }
    if ((small & ~PS2_FLOAT_SIGN) == 0) {
        /* Two zeros add up to -0 only if both are -0. */
        return (large & ~PS2_FLOAT_SIGN) == 0 ? (large & small) : large;
    }

    sign = large & PS2_FLOAT_SIGN;
    exponent = exponent_of(large);
    distance = exponent - exponent_of(small);

    /* Both mantissas get one extra bit at the bottom. */
    sum = mantissa_of(large) << 1;
    addend = distance > 24 ? 0 : mantissa_of(small) << 1 >> distance;

    if (((large ^ small) & PS2_FLOAT_SIGN) == 0) {
        sum += addend;
        if (sum >= HIDDEN << 2) {
            sum >>= 1;
            exponent++;
        }
    } else {
        sum -= addend;
        if (sum == 0) {
            return 0;
        }
        while (sum < HIDDEN << 1) {
            sum <<= 1;
            exponent--;
        }
    }
    return pack(sign, exponent, sum >> 1);
}

unsigned int ps2_float_sub(unsigned int a, unsigned int b) {
    return ps2_float_add(a, b ^ PS2_FLOAT_SIGN);
}

unsigned int ps2_float_mul(unsigned int a, unsigned int b) {
    unsigned int sign = (a ^ b) & PS2_FLOAT_SIGN;
    uint64_t product;
    int exponent;

    a = clean(a);
    b = clean(b);
    if (exponent_of(a) == 0 || exponent_of(b) == 0) {
        return sign;
    }
    exponent = exponent_of(a) + exponent_of(b) - EXPONENT_BIAS;
    product = (uint64_t)mantissa_of(a) * mantissa_of(b);
    if (product >> 47) {
        product >>= 1;
        exponent++;
    }
    return pack(sign, exponent, (unsigned int)(product >> 23));
}

unsigned int ps2_float_div(unsigned int a, unsigned int b) {
    unsigned int sign = (a ^ b) & PS2_FLOAT_SIGN;
    unsigned int quotient;
    int exponent;

    a = clean(a);
    b = clean(b);
    if (exponent_of(b) == 0) {
        return sign | PS2_FLOAT_MAX;
    }
    if (exponent_of(a) == 0) {
        return sign;
    }
    exponent = exponent_of(a) - exponent_of(b) + EXPONENT_BIAS;
    quotient = (unsigned int)(((uint64_t)mantissa_of(a) << 24) / mantissa_of(b));
    if (quotient >= HIDDEN << 1) {
        quotient >>= 1;
    } else {
        exponent--;
    }
    return pack(sign, exponent, quotient);
}

unsigned int ps2_float_sqrt(unsigned int a) {
    uint64_t square;
    unsigned int root = 0, bit;
    int exponent;

    a = clean(a);
    if (exponent_of(a) == 0) {
        return 0;
    }
    exponent = exponent_of(a) - EXPONENT_BIAS;
    square = (uint64_t)mantissa_of(a) << 23;
    if (exponent & 1) {
        square <<= 1;
        exponent--;
    }
    for (bit = HIDDEN; bit != 0; bit >>= 1) {
        uint64_t candidate = root | bit;
        if (candidate * candidate <= square) {
            root |= bit;
        }
    }
    return pack(0, exponent / 2 + EXPONENT_BIAS, root);
}

/* Map the bits to unsigned integers in the same order as the numbers. */
static unsigned int order_of(unsigned int bits) {
    return bits & PS2_FLOAT_SIGN ? ~bits : bits | PS2_FLOAT_SIGN;
}

unsigned int ps2_float_max(unsigned int a, unsigned int b) {
    return order_of(a) >= order_of(b) ? a : b;
}

unsigned int ps2_float_min(unsigned int a, unsigned int b) {
    return order_of(a) <= order_of(b) ? a : b;
}

unsigned int ps2_float_to_fixed(unsigned int a, int fraction_bits) {
    int negative = (a & PS2_FLOAT_SIGN) != 0;
    int shift = exponent_of(a) - EXPONENT_BIAS + fraction_bits - 23;
    unsigned int magnitude;

    if (exponent_of(a) == 0 || shift <= -24) {
        return 0;
    }
    if (shift >= 8) {
        return negative ? 0x80000000u : 0x7FFFFFFFu;
    }
    magnitude = shift >= 0 ? mantissa_of(a) << shift : mantissa_of(a) >> -shift;
    return negative ? 0u - magnitude : magnitude;
}

float ps2_fpu_sqrt(float value) {
    unsigned int bits = ps2_float_bits(value);
    if (exponent_of(bits) == 0) {
        return ps2_float_from_bits(bits & PS2_FLOAT_SIGN);
    }
    return ps2_float_from_bits(ps2_float_sqrt(bits));
}

float ps2_fpu_to_int_bits(float value) {
    return ps2_float_from_bits(ps2_float_to_fixed(ps2_float_bits(value), 0));
}

float ps2_fpu_from_int_bits(float value) {
    unsigned int bits = ps2_float_bits(value);
    unsigned int sign = bits & PS2_FLOAT_SIGN;
    unsigned int magnitude = sign ? 0u - bits : bits;
    int exponent = EXPONENT_BIAS + 23;
    if (magnitude == 0) {
        return 0.0f;
    }
    while (magnitude >= HIDDEN << 1) {
        magnitude >>= 1; /* cut off, not rounded */
        exponent++;
    }
    while (magnitude < HIDDEN) {
        magnitude <<= 1;
        exponent--;
    }
    return ps2_float_from_bits(pack(sign, exponent, magnitude));
}

int ps2_fpu_equal(float a, float b) {
    unsigned int x = clean(ps2_float_bits(a)), y = clean(ps2_float_bits(b));
    return x == y || ((x | y) & ~PS2_FLOAT_SIGN) == 0;
}

int ps2_fpu_less(float a, float b) {
    unsigned int x = clean(ps2_float_bits(a)), y = clean(ps2_float_bits(b));
    if (((x | y) & ~PS2_FLOAT_SIGN) == 0) {
        return 0;
    }
    return order_of(x) < order_of(y);
}
