/* Setting up the display. The decompilation has no C for these functions.
 *
 * The game draws each picture into one buffer. At a vertical blank, a packet copies it
 * into another one, which is the one that's shown. The copy is made of three layers: the
 * picture at half its brightness, and at a quarter a little higher and a little lower. That
 * evens out neighbouring lines, so that they don't flicker on an interlaced television.
 *
 * The PAL sizes are left out, and so is a mode that shows half as many lines: it needs
 * a flag that nothing in the decompilation sets. */
#include <stddef.h>

#include "bindings/graphics.h"
#include "game/data.h"
#include "game/decomp.h"
#include "game/draw.h"
#include "godhand/gameWork.h"
#include "godhand/gsPacket.h"

typedef unsigned long long u64;

/* The screen. The game's other code reads these too. */
enum { SCREEN_WIDTH = 0x200, SCREEN_HEIGHT = 0x1C0 };
int D_003C1180 = SCREEN_WIDTH;
int D_003C118C = SCREEN_HEIGHT;
float D_003C1184 = SCREEN_WIDTH;
unsigned int D_003C11AC = 0x2800;                      /* a texture that effects draw into */
int D_00586B80 = GS_WINDOW_CENTER - SCREEN_HEIGHT / 2; /* the top line */
float D_00586B88 = SCREEN_HEIGHT / 480.0f;             /* the height, as a part of a television's */

/* Where things are in video memory. A texture's address is 32 times this. The buffer
 * that's shown is at the start, where the game's program says. */
enum { PICTURE = DRAWN_PICTURE, DEPTH = 0xF8 };

enum { FORMAT_DEPTH_16 = 0x3A };

/* Registers that the decompilation's headers don't name. This code uses the second
 * context, so that it leaves alone what the game draws with. */
enum {
    GS_RGBAQ = 0x01,
    GS_UV = 0x03,
    GS_XYZF2 = 0x04,
    GS_TEX0_2 = 0x07,
    GS_TEX1_2 = 0x15,
    GS_XYOFFSET_2 = 0x19,
    GS_ALPHA_2 = 0x43,
    GS_TEST_2 = 0x48,
    GS_PABE = 0x49
};
enum { SPRITE = 6, TEXTURED = 0x10, BLENDED = 0x40, IN_PIXELS = 0x100, SECOND = 0x200 };

#define DMA_END 0x70000000u
#define GIF_LAST 0x8000u
#define GIF_ONE_REGISTER (1ull << 60)
#define ANY_REGISTER 0xEull

/* The registers for a picture, in 8-byte words from the start of the block. There are two
 * sets, for frames with an even and an odd number. What's drawn with has a set for each
 * of the chip's contexts, whose registers are in pairs of a value and a number. */
enum { DISPLAY_SIZE = 5, SMODE2 = 1, DISPFB = 2, DISPLAY = 3 };
static const int kDrawing[2][2] = {{12, 28}, {58, 74}};
static const int kClearColor[2] = {48, 94};
enum { FRAME = 0, ZBUF = 2 };

/* The packet that copies the picture. func_0030B148 sends it. */
_Alignas(16) char D_00752D80[0x1000];

/* The textures that effects draw into. */
typedef struct Target {
    unsigned char isUsed;
    unsigned char unk01;
    unsigned char unk02;
    unsigned short width;
    unsigned short height;
    int unk08;
    u64 unk10;
    u64 tex0;
    u64 unk20[18];
} Target;
enum { TARGET_COUNT = 5 };
Target D_00752780[TARGET_COUNT];

void func_00396158(void* buffers, short format, short width, short height, short depthTest, short depthFormat,
                   short clears);
int func_00309D40(int number); /* the logarithm to base 2, rounded up */

static u64* Put(u64* p, int number, u64 value) {
    p[0] = value;
    p[1] = (u64)number;
    return p + 2;
}

static u64 Gray(unsigned int level) {
    return level | level << 8 | level << 16 | 0x80000000u;
}

/* Copies the picture, this many sixteenths of a line lower. */
static u64* PutCopy(u64* p, int lower) {
    const int width = D_003C1180, height = D_003C118C;
    const int left = GS_WINDOW_CENTER - width / 2;
    const u64 top = (u64)((GS_WINDOW_CENTER - height / 2) * 16 + lower);
    const u64 bottom = top + (u64)height * 16;
    const u64 depth = 0x100;
    p = Put(p, GS_SCISSOR_2, GS_SET_SCISSOR(0, width - 1, 0, height - 1));
    p = Put(p, GS_UV, GS_SET_UV(8, 8));
    p = Put(p, GS_XYZF2, GS_SET_XYZ(left * 16, top, depth));
    p = Put(p, GS_UV, GS_SET_UV(width * 16 + 8, height * 16 + 8));
    return Put(p, GS_XYZF2, GS_SET_XYZ((left + width) * 16, bottom, depth));
}

/* Makes the packet that copies the picture. The original can also be asked for half as
 * many lines. */
void func_0030B870(int isHalf) {
    GameWork* work = &D_007474A0;
    u64* const start = (u64*)D_00752D80;
    u64* p = start + 4;
    const int shape = SPRITE | TEXTURED | IN_PIXELS | SECOND;
    const int isSmooth = !(work->flags5D8 & 0x8000);
    const int widthUnits = D_003C1180 / 64;
    const unsigned int half = (unsigned int)D_003C3CCC;
    int i;
    (void)isHalf;
    for (i = 0; i < 2; i++) {
        void* environment = (u64*)Game_DisplayBuffers() + kDrawing[work->field & 1][i];
        (i == 0 ? sceGsSetHalfOffset : func_003960D0)(environment, GS_WINDOW_CENTER, GS_WINDOW_CENTER, 0);
    }

    p = Put(p, GS_FRAME_2, GS_SET_FRAME(D_003C3CC8[0], widthUnits, D_003C3CC8[1], 0));
    p = Put(p, GS_TEXFLUSH, 0);
    p = Put(p, GS_TEX1_2, 0);
    p = Put(p, GS_PABE, 0);
    p = Put(p, GS_ALPHA_2, GS_SET_ALPHA(1, 2, 2, 0, 0x80)); /* add */
    p = Put(p, GS_TEST_2, GS_SET_TEST(0, 0, 0, 0, 0, 0, 1, GS_ZTST_ALWAYS));
    p = Put(p, GS_TEX0_2, GS_SET_TEX0(PICTURE * 32, widthUnits, 0, 9, 9, 1, 0, 0, 0, 0, 0, 0));
    p = Put(p, GS_PRIM, (u64)shape);
    p = Put(p, GS_RGBAQ, Gray(isSmooth ? half : 0x80));
    p = Put(p, GS_XYOFFSET_2,
            GS_SET_XYOFFSET((GS_WINDOW_CENTER - D_003C1180 / 2) * 16, (GS_WINDOW_CENTER - D_003C118C / 2) * 16));
    p = PutCopy(p, 0);
    if (isSmooth) {
        p = Put(p, GS_PRIM, (u64)(shape | BLENDED));
        p = Put(p, GS_RGBAQ, Gray((0x80 - half) / 2));
        p = PutCopy(p, -D_003C3CD0);
        p = PutCopy(p, D_003C3CD0);
    }
    p = Put(p, GS_TEST_2, GS_SET_TEST(0, 0, 0, 0, 0, 0, 1, GS_ZTST_GEQUAL));

    start[0] = DMA_END | (u64)((p - start) / 2 - 1);
    start[1] = 0;
    start[2] = GIF_ONE_REGISTER | GIF_LAST | (u64)((p - start) / 2 - 2);
    start[3] = ANY_REGISTER;
}

static u64 Replace(u64 value, int first, int count, u64 with) {
    const u64 mask = ((1ull << count) - 1) << first;
    return (value & ~mask) | (with << first & mask);
}

/* Fills in the registers for both pictures: the defaults of the PS2's library, then what
 * the game changes. */
void func_0030CB30(void) {
    const GameWork* work = &D_007474A0;
    u64* buffers = Game_DisplayBuffers();
    int i, j;
    func_00396158(buffers, 0, (short)D_003C1180, (short)D_003C118C, GS_ZTST_GEQUAL, FORMAT_DEPTH_16, 1);
    for (i = 0; i < 2; i++) {
        u64* shown = buffers + i * DISPLAY_SIZE;
        shown[SMODE2] = Replace(shown[SMODE2], 1, 1, 0);
        shown[DISPFB] = Replace(shown[DISPFB], 0, 9, 0);
        shown[DISPFB] = Replace(shown[DISPFB], 15, 5, D_003C3CC8[1]);
        /* Two fields of the game work move the picture on the television. */
        shown[DISPLAY] = Replace(shown[DISPLAY], 0, 12, shown[DISPLAY] + (u64)(long long)work->unk57C);
        shown[DISPLAY] = Replace(shown[DISPLAY], 12, 11, (shown[DISPLAY] >> 12) + (u64)(long long)work->unk580);
        for (j = 0; j < 2; j++) {
            u64* drawing = buffers + kDrawing[i][j];
            drawing[FRAME] = Replace(drawing[FRAME], 0, 9, PICTURE);
            drawing[FRAME] = Replace(drawing[FRAME], 24, 6, 0);
            drawing[ZBUF] = Replace(drawing[ZBUF], 0, 9, DEPTH);
        }
        buffers[kClearColor[i]] = (u64)((unsigned int)work->bgColor & 0xFFFFFF) | 0x3F800000ull << 32;
    }
}

/* Describes the textures that effects draw into. */
void func_0030CF10(void) {
    /* The address, the format and the logarithm of the height. */
    const unsigned int kinds[TARGET_COUNT][3] = {
        {0, 0, 8}, {PICTURE * 32, 0, 8}, {0x1F00, 0xA, 4}, {D_003C11AC, 0, 8}, {0x1B00, 0, 8}};
    const int widthUnits = (D_003C1180 + 63) / 64;
    int i;
    for (i = 0; i < TARGET_COUNT; i++) {
        Target* target = &D_00752780[i];
        target->isUsed = 1;
        target->unk01 = 0xFF;
        target->unk02 = 0;
        target->width = (unsigned short)D_003C1180;
        target->height = (unsigned short)D_003C118C;
        target->unk08 = 0;
        target->tex0 = GS_SET_TEX0(kinds[i][0], widthUnits, kinds[i][1], func_00309D40(D_003C1180), kinds[i][2], 1, 0,
                                   0, 0, 0, 0, 0);
        target->unk20[0] = 0;
    }
}
