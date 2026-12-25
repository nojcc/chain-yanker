/* Takes the place of the headers of the same name in external/libmpeg2, which have these
 * macros for one kind of processor each. This one works with any, and with any compiler. */
#ifndef IMPEG2_PLATFORM_MACROS_H
#define IMPEG2_PLATFORM_MACROS_H

#include "iv_datatypedef.h"

/* Turns the order of the four bytes around. */
#define CONV_LE_TO_BE(to, from) \
    to = ((from) >> 24) | ((from) >> 8 & 0xFF00) | ((from) & 0xFF00) << 8 | (from) << 24;

/* How many zeros a number starts with. */
static inline UWORD32 CLZ(UWORD32 number)
{
    UWORD32 count = 32;
    for (; number != 0; number >>= 1) {
        count--;
    }
    return count;
}

static inline WORD32 CLIP_BETWEEN(WORD32 low, WORD32 value, WORD32 high)
{
    return value < low ? low : value > high ? high : value;
}

#define CLIP_U8(value) CLIP_BETWEEN(0, value, 255)
#define CLIP_S12(value) CLIP_BETWEEN(-2048, value, 2047)
#define CLIP_S16(value) CLIP_BETWEEN(-32768, value, 32767)

#endif
