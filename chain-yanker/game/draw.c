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
#include "godhand/drawPrim.h"
#include "godhand/gameWork.h"
#include "godhand/gsPacket.h"
#include "godhand/tim2.h"

typedef unsigned long long u64;

/* Registers that the decompilation's headers don't name, for the first context. */
enum {
    GS_RGBAQ = 0x01,
    GS_ST = 0x02,
    GS_TEX0_1 = 0x06,
    GS_CLAMP_1 = 0x08,
    GS_TEX1_1 = 0x14,
    GS_ALPHA_1 = 0x42,
    GS_TEST_1 = 0x47,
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

enum { TRIANGLE_STRIP = 4, SPRITE = 6, TEXTURED = 0x10, BLENDED = 0x40 };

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

void MtxInitRotVec(float* matrix, const void* angles, unsigned char order);
char* PostInc_D_00566E10_0015B0F0_15B0F0(int size);
int func_00151630(char* file);
void func_0031A600(char* lists, int list, int priority, void* packet);
void func_0031A650(void* lists, int list, unsigned int priority, void* first, void* last);

void Game_AddPacketMemory(void) {
    Ps2_AddMemory(D_00754C80, sizeof(D_00754C80));
    Ps2_AddMemory(D_004A6E10, sizeof(D_004A6E10));
    Ps2_AddMemory(sUpload, sizeof(sUpload));
    Ps2_AddMemory(D_00752D80, sizeof(D_00752D80));
}

/* This one only calls the other. */
void Tramp_func_0015B0C0_0015B0A0(void) {
    func_0015B0C0();
}

void func_0030D258(void) {
    Ps2_ResetGraphics();
}

/* The original starts the DMA controller, which sends the lists while the game goes
 * on. Here they have been drawn when this returns. */
void func_0031A538(int* lists) {
    const int odd = D_007474A0.frame & 1;
    Ps2_SendPackets(Ps2_Pointer((unsigned int)lists[odd * 32]));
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

/* Queues a shape with four corners, as two triangles in one colour. The original also
 * takes corners in the world, which need the camera. The port doesn't have one, so it
 * only takes the ones on the screen. */
void* Gp_draw_poly4(void* v, int color, int isScreen, void* ctx, int list, int priority) {
    const float (*corners)[4] = v;
    const cScrTexCfg* cfg = ctx;
    const int left = (GS_WINDOW_CENTER - D_003C1180 / 2) << 4;
    const int top = D_00586B80 << 4;
    int i;
    u64* p = (u64*)PostInc_D_00566E10_0015B0F0_15B0F0(0xB0);
    if (p == NULL || !isScreen) {
        return NULL;
    }
    p[0] = DMA_CNT | 10;
    p[1] = WORDS(VIF_FLUSH, VIF_DIRECT | 10);
    p[2] = 3ull << 60 | 1;
    p[3] = ANY_REGISTER | ANY_REGISTER << 4 | ANY_REGISTER << 8;
    p[4] = GS_TEXFLUSH_DATA;
    p[5] = GS_TEXFLUSH;
    p[6] = GS_SET_ALPHA(0, 1, 0, 1, 0x80);
    p[7] = GS_ALPHA_1;
    p[8] = GS_SET_TEST(0, 0, 0, 0, 0, 0, 1, GS_ZTST_GEQUAL);
    p[9] = GS_TEST_1;
    p[10] = GIF_ONE_REGISTER | GIF_SHAPE(TRIANGLE_STRIP | BLENDED) | GIF_LAST | 5;
    p[11] = ANY_REGISTER;
    p[12] = (unsigned int)color | FloatBits(1.0f) << 32;
    p[13] = GS_RGBAQ;
    for (i = 0; i < 4; i++) {
        _Alignas(16) int corner[4];
        sceVu0FTOI4Vector(corner, (void*)corners[i]);
        /* Only the lowest 16 bits of x and y count. The rest of x spills into y, and the
         * rest of y into the depth, as in the original. */
        p[14 + i * 2] =
            GS_SET_XYZ((long long)(corner[0] + left), (long long)(corner[1] + top), (long long)(corner[2] >> 4));
        p[15 + i * 2] = i == 0 ? GS_XYZ3 : GS_XYZ2;
    }
    if (cfg != NULL && (cfg->mode & SCR_TEX_TEST)) {
        p[8] = cfg->test;
    }
    if (cfg != NULL && (cfg->mode & TEX_BLEND)) {
        p[6] = TEX_BLEND_VALUE(cfg);
    }
    func_0031A600(D_00754C80, list, priority, p);
    return p;
}

void* Gp_draw_polyFT4(void* v, unsigned int color, int isScreen, void* tex, int image, int palette, void* ctx, int list,
                      int priority) {
    const float (*corners)[4] = v;
    const cScrTexCfg* cfg = ctx;
    const int left = (GS_WINDOW_CENTER - D_003C1180 / 2) << 4;
    const int top = D_00586B80 << 4;
    const int mode = cfg != NULL ? cfg->mode : 0;
    float uv[4][2] = {{0.0f, 0.0f}, {1.0f, 0.0f}, {0.0f, 1.0f}, {1.0f, 1.0f}};
    GsTex0 tex0 = {0};
    u64 texture;
    int i;
    u64* p;
    if (!isScreen || (p = (u64*)PostInc_D_00566E10_0015B0F0_15B0F0(0x290)) == NULL) {
        return NULL;
    }
    switch (func_00151630(tex)) {
    case 0:
        func_0015E0A0(p, tex, image, palette, &tex0);
        break;
    case 1:
        func_0015E2E0(p, tex, image, palette, &tex0);
        break;
    case 2:
        func_0015DDF8((struct TexUpPacket*)p, tex, image, palette, &tex0);
        tex0.TBP0 = (tex0.TBP0 + (unsigned int)image) & 0x3FFF;
        tex0.CBP = (unsigned int)palette & 0x3FFF;
        tex0.TCC = 1;
        break;
    default:
        return NULL;
    }
    memcpy(&texture, &tex0, sizeof(texture));
    if (mode & SCR_TEX_RECT) {
        uv[0][0] = uv[2][0] = cfg->u0;
        uv[0][1] = uv[1][1] = cfg->v0;
        uv[1][0] = uv[3][0] = cfg->u1;
        uv[2][1] = uv[3][1] = cfg->v1;
    }
    if (mode & TEX_CORNERS) {
        memcpy(uv, (const char*)cfg + offsetof(cScrTexCfg, u0), sizeof(uv));
    }
    p += UPLOAD_SIZE * 2 / 8;
    p[0] = DMA_CNT | 17;
    p[1] = WORDS(VIF_FLUSH, VIF_DIRECT | 17);
    p[2] = GIF_ONE_REGISTER | 6;
    p[3] = ANY_REGISTER;
    p[4] = GS_TEXFLUSH_DATA;
    p[5] = GS_TEXFLUSH;
    p[6] = GS_SET_ALPHA(0, 1, 0, 1, 0x80);
    p[7] = GS_ALPHA_1;
    p[8] = mode & SCR_TEX_TEST ? cfg->test : GS_SET_TEST(0, 0, 0, 0, 0, 0, 1, GS_ZTST_GEQUAL);
    p[9] = GS_TEST_1;
    p[10] = 0;
    if (mode & TEX_CLAMP) {
        memcpy(&p[10], &cfg->unk38[8], sizeof(p[10]));
    }
    p[11] = GS_CLAMP_1;
    p[12] = texture;
    p[13] = GS_TEX0_1;
    p[14] = 1 << 5 | 1 << 6; /* smooth when it's larger and when it's smaller */
    p[15] = GS_TEX1_1;
    p[16] = GIF_ONE_REGISTER | GIF_SHAPE(TRIANGLE_STRIP | TEXTURED | BLENDED) | GIF_LAST | 9;
    p[17] = ANY_REGISTER;
    p[18] = color | FloatBits(1.0f) << 32;
    p[19] = GS_RGBAQ;
    for (i = 0; i < 4; i++) {
        _Alignas(16) int corner[4];
        sceVu0FTOI4Vector(corner, (void*)corners[i]);
        p[20 + i * 4] = FloatBits(uv[i][0]) | FloatBits(uv[i][1]) << 32;
        p[21 + i * 4] = GS_ST;
        p[22 + i * 4] =
            GS_SET_XYZ((long long)(corner[0] + left), (long long)(corner[1] + top), (long long)(corner[2] >> 4));
        p[23 + i * 4] = i == 0 ? GS_XYZ3 : GS_XYZ2;
    }
    p[36] = DMA_END;
    p[37] = WORDS(VIF_FLUSH, 0);
    func_0031A650(D_00754C80, list, (unsigned int)priority, p - UPLOAD_SIZE * 2 / 8, &p[36]);
    return p - UPLOAD_SIZE * 2 / 8;
}

/* Queues a rectangle around a place on the screen, turned by an angle. The width and the
 * height are from the middle to an edge. */
void func_0015C928(float x, float y, float z, float width, float height, float angle, unsigned int color,
                   cScrTexCfg* cfg, int list, int priority, int startsInMiddle) {
    /* The original does this for a television of 640 by 480. */
    const float scaleX = (float)D_003C1180 / 640.0f / (448.0f / 480.0f);
    const float scaleY = D_00586B88;
    const float left = startsInMiddle & 1 ? 0.0f : -width;
    _Alignas(16) float corners[4][4] = {
        {left, -height, z, 1.0f}, {width, -height, z, 1.0f}, {left, height, z, 1.0f}, {width, height, z, 1.0f}};
    _Alignas(16) float matrix[4][4];
    _Alignas(16) const float turn[4] = {0.0f, 0.0f, angle, 1.0f};
    int i;
    MtxInitRotVec(matrix[0], turn, 0);
    for (i = 0; i < 4; i++) {
        _Alignas(16) float turned[4];
        sceVu0ApplyMatrix(turned, matrix, corners[i]);
        corners[i][0] = turned[0] * scaleX + x;
        corners[i][1] = turned[1] * scaleY + y;
        corners[i][2] = turned[2];
    }
    Gp_draw_poly4(corners, (int)color, 1, cfg, list, priority);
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
