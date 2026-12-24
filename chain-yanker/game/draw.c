/* The parts of the game's drawing code that the decompilation has no C for, or that
 * write to the PS2's hardware. The packets are the original's, value for value.
 *
 * The addresses in them are the PS2's, so the memory they point at has to be
 * registered with the library first. Ps2_Address and Ps2_Pointer convert them. */
#include "game/draw.h"

#include <stddef.h>
#include <string.h>

#include "bindings/graphics.h"
#include "bindings/vu0.h"
#include "game/decomp.h"
#include "godhand/cScrSpriteDraw.h"
#include "godhand/drawPrim.h"
#include "godhand/gameWork.h"
#include "godhand/gsPacket.h"
#include "godhand/tim2.h"

typedef unsigned long long u64;

/* The screen, as func_0030B870 sets it up for NTSC. */
enum { SCREEN_WIDTH = 0x200, SCREEN_HEIGHT = 0x1C0, SCREEN_TOP = 0x720 };
int D_003C1180 = SCREEN_WIDTH;
int D_003C118C = SCREEN_HEIGHT;
int D_00586B80 = SCREEN_TOP;

/* The picture is at the start of video memory, and the depth buffer follows it. Both
 * are in units of 2048 words. */
enum { PICTURE = 0, DEPTH = 0x70 };

/* Registers that the decompilation's headers don't name, for the first context. */
enum {
    GS_RGBAQ = 0x01,
    GS_ST = 0x02,
    GS_TEX0_1 = 0x06,
    GS_CLAMP_1 = 0x08,
    GS_XYOFFSET_1 = 0x18,
    GS_SCISSOR_1 = 0x40,
    GS_TEST_1 = 0x47,
    GS_FRAME_1 = 0x4C,
    GS_ZBUF_1 = 0x4E,
    GS_BITBLTBUF = 0x50,
    GS_TRXPOS = 0x51,
    GS_TRXREG = 0x52,
    GS_TRXDIR = 0x53
};

/* Parts of packets. A tag for the DMA controller is followed by two codes for VIF1. */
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

enum { SPRITE = 6, TEXTURED = 0x10 };

_Alignas(16) char D_00754C80[PACKET_LISTS_SIZE];

/* The packets for two frames. */
_Alignas(16) char D_004A6E10[2 * PACKET_BUFFER_SIZE];
char* D_00566E10; /* where the next one goes */

char* Game_PacketBuffer(int odd) {
    return D_004A6E10 + odd * PACKET_BUFFER_SIZE;
}

/* The packet that copies the font. */
enum { UPLOAD_SIZE = 0xB0 };
_Alignas(16) static u64 sUpload[2 * UPLOAD_SIZE / 8 + 2];

char* PostInc_D_00566E10_0015B0F0_15B0F0(int size);
void func_0031A650(void* lists, int list, unsigned int priority, void* first, void* last);

void Game_AddPacketMemory(void) {
    Ps2_AddMemory(D_00754C80, sizeof(D_00754C80));
    Ps2_AddMemory(D_004A6E10, sizeof(D_004A6E10));
    Ps2_AddMemory(sUpload, sizeof(sUpload));
}

/* This one only calls the other. */
void Tramp_func_0015B0C0_0015B0A0(void) {
    func_0015B0C0();
}

void func_0030D258(void) {
    Ps2_ResetGraphics();
}

/* The original sets up the display for the next field, swaps the two pictures and
 * clears the new one. The port has one picture, because the window has a copy of it. */
void func_0030CAA0(void) {
    const int left = GS_WINDOW_CENTER - D_003C1180 / 2;
    const u64 noTest = GS_SET_TEST(0, 0, 0, 0, 0, 0, 1, GS_ZTST_ALWAYS);
    Ps2_WriteRegister(GS_FRAME_1, GS_SET_FRAME(PICTURE, SCREEN_WIDTH / 64, 0, 0));
    Ps2_WriteRegister(GS_ZBUF_1, GS_SET_ZBUF(DEPTH, 0, 0));
    Ps2_WriteRegister(GS_XYOFFSET_1, GS_SET_XYOFFSET(left << 4, D_00586B80 << 4));
    Ps2_WriteRegister(GS_SCISSOR_1, GS_SET_SCISSOR(0, D_003C1180 - 1, 0, D_003C118C - 1));
    Ps2_WriteRegister(GS_TEST_1, noTest);
    Ps2_WriteRegister(GS_PRIM, SPRITE);
    Ps2_WriteRegister(GS_RGBAQ, 0);
    Ps2_WriteRegister(GS_XYZ2, GS_SET_XYZ(left << 4, D_00586B80 << 4, 0));
    Ps2_WriteRegister(GS_XYZ2, GS_SET_XYZ((left + D_003C1180) << 4, (D_00586B80 + D_003C118C) << 4, 0));
}

/* The original starts the DMA controller, which sends the lists while the game goes
 * on. Here they have been drawn when this returns, so the picture is shown at once. */
void func_0031A538(int* lists) {
    const int odd = D_007474A0.frame & 1;
    Ps2_SendPackets(Ps2_Pointer((unsigned int)lists[odd * 32]));
    Ps2_ShowFrame(PICTURE, SCREEN_WIDTH / 64, D_003C1180, D_003C118C);
}

static u64 FloatBits(float value) {
    unsigned int bits;
    memcpy(&bits, &value, sizeof(bits));
    return bits;
}

/* Queues a textured sprite. It has the texture that was selected last. */
void* func_0015DB30(cScrVtx* v, unsigned int color, void* tex, cScrTexCfg* cfg, int kind, int prio) {
    const int left = (GS_WINDOW_CENTER - D_003C1180 / 2) << 4;
    const int top = D_00586B80 << 4;
    float u0 = 0.0f, v0 = 0.0f, u1 = 1.0f, v1 = 1.0f;
    u64 test = GS_SET_TEST(1, 5, 0x80, 0, 0, 0, 1, GS_ZTST_GEQUAL);
    int first[4], last[4];
    u64* p = (u64*)PostInc_D_00566E10_0015B0F0_15B0F0(0xA0);
    (void)tex;
    if (p == NULL) {
        return NULL;
    }
    sceVu0FTOI4Vector(first, &v[0].x);
    sceVu0FTOI4Vector(last, &v[1].x);
    if (cfg != NULL && (cfg->mode & SCR_TEX_TEST)) {
        test = cfg->test;
    }
    if (cfg != NULL && (cfg->mode & SCR_TEX_RECT)) {
        u0 = cfg->u0;
        v0 = cfg->v0;
        u1 = cfg->u1;
        v1 = cfg->v1;
    }
    p[0] = DMA_CNT | 8;
    p[1] = WORDS(VIF_FLUSH, VIF_DIRECT | 8);
    p[2] = GIF_ONE_REGISTER | 1;
    p[3] = ANY_REGISTER;
    p[4] = test;
    p[5] = GS_TEST_1;
    p[6] = GIF_ONE_REGISTER | GIF_SHAPE(SPRITE | TEXTURED) | GIF_LAST | 5;
    p[7] = ANY_REGISTER;
    p[8] = color | FloatBits(1.0f) << 32;
    p[9] = GS_RGBAQ;
    p[10] = FloatBits(u0) | FloatBits(v0) << 32;
    p[11] = GS_ST;
    p[12] = GS_SET_XYZ(first[0] + left, first[1] + top, first[2] >> 4);
    p[13] = GS_XYZ3;
    p[14] = FloatBits(u1) | FloatBits(v1) << 32;
    p[15] = GS_ST;
    p[16] = GS_SET_XYZ(last[0] + left, last[1] + top, last[2] >> 4);
    p[17] = GS_XYZ2;
    p[18] = DMA_END;
    p[19] = WORDS(VIF_FLUSH, 0);
    func_0031A650(D_00754C80, kind, (unsigned int)prio, p, &p[18]);
    return p;
}

/* Makes the packet that copies an image to video memory. */
static void MakeUpload(u64* p, int psm, int tbp, int tbw, int w, int h, const void* data) {
    const int bits = psm == 0x14 ? 4 : psm == 0x13 ? 8 : 32;
    const unsigned int size = (unsigned int)(w * h * bits / 8 + 15) / 16;
    p[0] = DMA_CNT | 6;
    p[1] = WORDS(VIF_FLUSH, VIF_DIRECT | 6);
    p[2] = GIF_ONE_REGISTER | GIF_LAST | 4;
    p[3] = ANY_REGISTER;
    p[4] = (u64)tbp << 32 | (u64)tbw << 48 | (u64)psm << 56;
    p[5] = GS_BITBLTBUF;
    p[6] = 0;
    p[7] = GS_TRXPOS;
    p[8] = WORDS(w, h);
    p[9] = GS_TRXREG;
    p[10] = 0;
    p[11] = GS_TRXDIR;
    p[12] = GIF_IMAGE | GIF_LAST | size;
    p[13] = 0;
    p[14] = WORDS(DMA_REF | size, Ps2_Address(data));
    p[15] = WORDS(0, VIF_DIRECT | size);
    p[16] = DMA_CNT | 2;
    p[17] = WORDS(VIF_FLUSH, VIF_DIRECT | 2);
    p[18] = GIF_ONE_REGISTER | GIF_LAST | 1;
    p[19] = ANY_REGISTER;
    p[20] = GS_TEXFLUSH_DATA;
    p[21] = GS_TEXFLUSH;
}

/* The image's packet. */
void func_0015E510(void* work, int psm, int tbp, int tbw, int w, int h, char* data) {
    MakeUpload(work, psm, tbp, tbw, w, h, data);
}

/* The palette's packet, which follows it. */
void func_0015E8B8(void* work, int psm, int tbp, int tbw, int w, int h, char* data) {
    MakeUpload((u64*)((char*)work + UPLOAD_SIZE), psm, tbp, tbw, w, h, data);
}

/* The game trusts its files. This finds out whether it can. */
static int IsReadable(const void* file, unsigned int size) {
    const Tim2FileHdr* header = file;
    const Tim2PicHdr* picture;
    unsigned int start, left, bits, colors;
    if (size < sizeof(*header) || memcmp(header->id, "TIM2", 4) != 0) {
        return 0;
    }
    start = header->format == 0 ? sizeof(*header) : 0x80;
    if (size < start + sizeof(*picture)) {
        return 0;
    }
    picture = (const Tim2PicHdr*)((const char*)file + start);
    if ((picture->imageType != 4 && picture->imageType != 5) || picture->width == 0 || picture->height == 0) {
        return 0;
    }
    left = size - start;
    bits = picture->imageType == 4 ? 4 : 8;
    colors = picture->imageType == 4 ? 16 : 256;
    /* Packets are made of 16 bytes. */
    return (start + picture->headerSize) % 16 == 0 && picture->imageSize % 16 == 0 && picture->headerSize <= left &&
           picture->imageSize <= left - picture->headerSize &&
           colors * 4 <= left - picture->headerSize - picture->imageSize &&
           (u64)picture->width * picture->height * bits / 8 <= picture->imageSize;
}

int Game_LoadTexture(void* file, unsigned int size, int image, int palette) {
    GsTex0 tex0;
    u64 value;
    if (!IsReadable(file, size)) {
        return 0;
    }
    func_0015E0A0(sUpload, file, image, palette, &tex0);
    sUpload[2 * UPLOAD_SIZE / 8] = DMA_END;
    sUpload[2 * UPLOAD_SIZE / 8 + 1] = 0;
    Ps2_SendPackets(sUpload);
    memcpy(&value, &tex0, sizeof(value));
    Ps2_WriteRegister(GS_TEX0_1, value);
    return 1;
}
