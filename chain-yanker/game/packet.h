/* What packets for the graphics chip are made of. The decompilation's godhand/gsPacket.h
 * has more of the values. */
#ifndef GAME_PACKET_H
#define GAME_PACKET_H

#include "godhand/gsPacket.h"

typedef unsigned long long u64;

/* Registers that the decompilation's headers don't name. The ones that a context has are
 * for the first. */
enum {
    GS_RGBAQ = 0x01,
    GS_ST = 0x02,
    GS_UV = 0x03,
    GS_TEX0_1 = 0x06,
    GS_CLAMP_1 = 0x08,
    GS_TEX1_1 = 0x14,
    GS_TEXA = 0x3B,
    GS_ALPHA_1 = 0x42,
    GS_TEST_1 = 0x47,
    GS_BITBLTBUF = 0x50,
    GS_TRXPOS = 0x51,
    GS_TRXREG = 0x52,
    GS_TRXDIR = 0x53
};

/* A tag for the DMA controller is followed by two codes for VIF1. */
#define DMA_CNT 0x10000000u
#define DMA_NEXT 0x20000000u
#define DMA_REF 0x30000000u
#define DMA_END 0x70000000u
#define VIF_FLUSH 0x11000000u
#define VIF_DIRECT 0x50000000u
#define WORDS(low, high) ((u64)(unsigned int)(low) | (u64)(unsigned int)(high) << 32)
#define GIF_LAST 0x8000u
#define GIF_ONE_REGISTER (1ull << 60)
#define GIF_IMAGE (2ull << 58)
#define GIF_SHAPE(shape) (1ull << 46 | (u64)(shape) << 47)
#define ANY_REGISTER 0xEull /* the register's number is with its value */

/* Shapes, and what they can have. */
enum { TRIANGLE_STRIP = 4, SPRITE = 6, TEXTURED = 0x10, BLENDED = 0x40, IN_PIXELS = 0x100 };

#endif
