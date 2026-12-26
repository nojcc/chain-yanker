/* The parts of the game's drawing code that the decompilation has no C for, or that make packets for the PS2's graphics
 * chip. The parameters that say how to draw still have the values of the chip's registers, because the rest of the
 * game's code passes them on. */
#include "game/draw.h"

#include <stddef.h>

#include "bindings/system.h"
#include "bindings/vu0.h"
#include "godhand/drawPrim.h"
#include "godhand/fileBuf.h"
#include "godhand/gameWork.h"
#include "godhand/gsPacket.h"
#include "ps2/libc.h"

typedef unsigned long long u64;

/* The packets, in bytes: how much memory each one takes, and where it has the value for TEST. */
enum { SPRITE_SIZE = 0xA0, SPRITE_TEST = 0x20 };
enum { POLY4_SIZE = 0xB0, POLY4_TEST = 0x40 };
enum { POLY_FT4_SIZE = 0x290 };
_Static_assert(offsetof(Shape, test) == SPRITE_TEST && sizeof(Shape) <= POLY4_SIZE - (POLY4_TEST - SPRITE_TEST),
               "A shape fits in the packets");

enum { LIST_COUNT = 10, PLACE_COUNT = 2101 };
static const short kPlaceCounts[LIST_COUNT] = {2, 16, 1024, 6, 13, 1024, 9, 2, 3, 2};

/* The first shape in each place, list after list. */
static Shape* sPlaces[PLACE_COUNT];
static int sIsPartLeftOut; /* lists 1 to 3 aren't drawn */

void MtxInitRotVec(float* matrix, const void* angles, unsigned char order);
char* PostInc_D_00566E10_0015B0F0_15B0F0(int size);

/* This one only calls the other. */
void Tramp_func_0015B0C0_0015B0A0(void) {
    func_0015B0C0();
}

void func_0031A0E8(char* lists) {
    func_0031A338(lists);
}

void func_0031A338(void* lists) {
    (void)lists;
    memset(sPlaces, 0, sizeof(sPlaces));
    sIsPartLeftOut = (D_007474A0.flags & GAMEWORK_SKIP_PKT_1_3) != 0;
}

void Game_QueueShape(Shape* shape, int list, unsigned int priority) {
    Shape** place = sPlaces;
    unsigned int count;
    int i;
    if (list < 0 || list >= LIST_COUNT || priority == 0) {
        return;
    }
    for (i = 0; i < list; i++) {
        place += kPlaceCounts[i];
    }
    count = (unsigned int)kPlaceCounts[list];
    place += count - (priority < count ? priority : count);
    shape->next = *place;
    *place = shape;
}

static void DrawShape(const Shape* shape) {
    const unsigned int test = (unsigned int)shape->test;
    DrawStyle style;
    memset(&style, 0, sizeof(style));
    if (shape->image != NULL) {
        style.texture = shape->width != 0 ? Draw_FindPicture(shape->image, shape->width, shape->height)
                                          : Draw_FindTexture(shape->image);
        if (style.texture == 0) {
            return;
        }
        style.keepsSides = 1; /* what waits next to the screen stays hidden */
    }
    style.isSmooth = shape->isSmooth;
    style.repeatsAcross = shape->repeatsAcross;
    style.repeatsDown = shape->repeatsDown;
    style.blend = shape->blend;
    style.opacityTest = test & 1 ? (int)(test >> 1 & 7) : DRAW_ANY_OPACITY;
    style.opacity = (int)(test >> 4 & 0xFF);
    style.depthTest = (int)(test >> 17 & 3);
    Draw_Shape(shape->corners, 4, &style);
}

/* The original starts the DMA controller, which sends the lists while the game goes on. Here they have been drawn when
 * this returns. */
void func_0031A538(int* lists) {
    const int listCount = GameWork_isPal() ? LIST_COUNT : LIST_COUNT - 1;
    Shape* const* place = sPlaces;
    int list, i;
    (void)lists;
    for (list = 0; list < listCount; list++) {
        const int isLeftOut = sIsPartLeftOut && list >= 1 && list <= 3;
        for (i = 0; i < kPlaceCounts[list]; i++, place++) {
            const Shape* shape;
            for (shape = isLeftOut ? NULL : *place; shape != NULL; shape = shape->next) {
                DrawShape(shape);
            }
        }
    }
}

void Game_SetCorner(DrawCorner* corner, const float* place, float u, float v, unsigned int color) {
    /* The game's places have 4 bits for the parts of a pixel, and its depths none. */
    int parts[4];
    sceVu0FTOI4Vector(parts, (void*)place);
    corner->x = (float)parts[0] / 16.0f;
    corner->y = (float)parts[1] / 16.0f;
    corner->depth = (float)(parts[2] >> 4) / 65535.0f;
    corner->u = u;
    corner->v = v;
    corner->color = color;
}

/* The part of a packet's memory that a shape has, if the packet has the value for TEST at this place. */
static Shape* ShapeIn(char* packet, int testPlace, u64 test, const void* image) {
    Shape* shape = (Shape*)(packet + testPlace - offsetof(Shape, test));
    memset(shape, 0, sizeof(*shape));
    shape->test = test;
    shape->image = image;
    return shape;
}

/* Sets how a shape is blended, from a value for the register ALPHA. */
static void SetBlend(Shape* shape, u64 alpha) {
    int i;
    if ((alpha & 0xFF) == GS_SET_ALPHA(0, 1, 0, 1, 0)) {
        shape->blend = DRAW_MIX;
        return;
    }
    if (alpha == GS_SET_ALPHA(1, 2, 2, 0, 0x80)) {
        shape->blend = DRAW_ADD;
    } else if (alpha == GS_SET_ALPHA(1, 0, 2, 2, 0x80)) {
        shape->blend = DRAW_TAKE_AWAY;
    } else {
        static int isLogged;
        if (!isLogged) {
            isLogged = 1;
            Ps2_LogWarning("Something is drawn in a way that the port doesn't support yet");
        }
        return;
    }
    /* These two take the whole colour, whatever its opacity is. */
    for (i = 0; i < 4; i++) {
        shape->corners[i].color = (shape->corners[i].color & 0xFFFFFF) | 0x80000000u;
    }
}

/* Queues a rectangle with the debug text's font. In the original it has the texture that was selected last, but only
 * that text uses it, and nothing there selects the font. */
void* func_0015DB30(cScrVtx* v, unsigned int color, void* tex, cScrTexCfg* cfg, int kind, int prio) {
    const int mode = cfg != NULL ? cfg->mode : 0;
    float u[2] = {0.0f, 1.0f}, w[2] = {0.0f, 1.0f};
    char* packet = PostInc_D_00566E10_0015B0F0_15B0F0(SPRITE_SIZE);
    Shape* shape;
    int i;
    (void)tex;
    if (packet == NULL) {
        return NULL;
    }
    if (mode & SCR_TEX_RECT) {
        u[0] = cfg->u0;
        w[0] = cfg->v0;
        u[1] = cfg->u1;
        w[1] = cfg->v1;
    }
    shape =
        ShapeIn(packet, SPRITE_TEST,
                mode & SCR_TEX_TEST ? cfg->test : GS_SET_TEST(1, 5, 0x80, 0, 0, 0, 1, GS_ZTST_GEQUAL), D_0061B280.buf);
    shape->repeatsAcross = shape->repeatsDown = 1;
    for (i = 0; i < 4; i++) {
        const float place[4] = {v[i & 1].x, v[i >> 1].y, v[1].z, 1.0f};
        Game_SetCorner(&shape->corners[i], place, u[i & 1], w[i >> 1], color);
    }
    Game_QueueShape(shape, kind, (unsigned int)prio);
    return packet;
}

/* Queues a shape with four corners in one colour. The original also takes corners in the world, which need the camera.
 * The port doesn't have one, so it only takes the ones on the screen. */
void* Gp_draw_poly4(void* v, int color, int isScreen, void* ctx, int list, int priority) {
    const float (*corners)[4] = v;
    const cScrTexCfg* cfg = ctx;
    const int mode = cfg != NULL ? cfg->mode : 0;
    char* packet = PostInc_D_00566E10_0015B0F0_15B0F0(POLY4_SIZE);
    Shape* shape;
    int i;
    if (packet == NULL || !isScreen) {
        return NULL;
    }
    shape = ShapeIn(packet, POLY4_TEST,
                    mode & SCR_TEX_TEST ? cfg->test : GS_SET_TEST(0, 0, 0, 0, 0, 0, 1, GS_ZTST_GEQUAL), NULL);
    for (i = 0; i < 4; i++) {
        Game_SetCorner(&shape->corners[i], corners[i], 0.0f, 0.0f, (unsigned int)color);
    }
    SetBlend(shape, mode & TEX_BLEND ? TEX_BLEND_VALUE(cfg) : GS_SET_ALPHA(0, 1, 0, 1, 0x80));
    Game_QueueShape(shape, list, (unsigned int)priority);
    return packet;
}

/* The original also takes the places in video memory that it copies the texture and its palette to. */
void* Gp_draw_polyFT4(void* v, unsigned int color, int isScreen, void* tex, int image, int palette, void* ctx, int list,
                      int priority) {
    const float (*corners)[4] = v;
    const cScrTexCfg* cfg = ctx;
    const int mode = cfg != NULL ? cfg->mode : 0;
    float uv[4][2] = {{0.0f, 0.0f}, {1.0f, 0.0f}, {0.0f, 1.0f}, {1.0f, 1.0f}};
    char* packet;
    Shape* shape;
    int i;
    (void)image;
    (void)palette;
    if (!isScreen || (packet = PostInc_D_00566E10_0015B0F0_15B0F0(POLY_FT4_SIZE)) == NULL) {
        return NULL;
    }
    if (mode & SCR_TEX_RECT) {
        uv[0][0] = uv[2][0] = cfg->u0;
        uv[0][1] = uv[1][1] = cfg->v0;
        uv[1][0] = uv[3][0] = cfg->u1;
        uv[2][1] = uv[3][1] = cfg->v1;
    }
    if (mode & TEX_CORNERS) {
        memcpy(uv, (const char*)cfg + offsetof(cScrTexCfg, u0), sizeof(uv));
    }
    shape = ShapeIn(packet, POLY_FT4_TEST * 8,
                    mode & SCR_TEX_TEST ? cfg->test : GS_SET_TEST(0, 0, 0, 0, 0, 0, 1, GS_ZTST_GEQUAL), tex);
    shape->isSmooth = 1;
    /* CLAMP has 2 bits for each direction, which are 0 if the texture repeats. */
    shape->repeatsAcross = !(mode & TEX_CLAMP) || (TEX_CLAMP_VALUE(cfg) & 3) == 0;
    shape->repeatsDown = !(mode & TEX_CLAMP) || (TEX_CLAMP_VALUE(cfg) >> 2 & 3) == 0;
    for (i = 0; i < 4; i++) {
        Game_SetCorner(&shape->corners[i], corners[i], uv[i][0], uv[i][1], color);
    }
    SetBlend(shape, GS_SET_ALPHA(0, 1, 0, 1, 0x80));
    Game_QueueShape(shape, list, (unsigned int)priority);
    return packet;
}

/* Queues a rectangle around a place on the screen, turned by an angle. The width and the height are from the middle to
 * an edge. */
void func_0015C928(float x, float y, float z, float width, float height, float angle, unsigned int color,
                   cScrTexCfg* cfg, int list, int priority, int startsInMiddle) {
    /* The original does this for a television of 640 by 480. */
    const float scaleX = (float)D_003C1180 / 640.0f / (448.0f / 480.0f);
    const float scaleY = D_00586B88;
    const float left = startsInMiddle & 1 ? 0.0f : -width;
    float corners[4][4] = {
        {left, -height, z, 1.0f}, {width, -height, z, 1.0f}, {left, height, z, 1.0f}, {width, height, z, 1.0f}};
    float matrix[4][4];
    const float turn[4] = {0.0f, 0.0f, angle, 1.0f};
    int i;
    MtxInitRotVec(matrix[0], turn, 0);
    for (i = 0; i < 4; i++) {
        float turned[4];
        sceVu0ApplyMatrix(turned, matrix, corners[i]);
        corners[i][0] = turned[0] * scaleX + x;
        corners[i][1] = turned[1] * scaleY + y;
        corners[i][2] = turned[2];
    }
    Gp_draw_poly4(corners, (int)color, 1, cfg, list, priority);
}
