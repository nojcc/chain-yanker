/* The way from the game's drawing code to the screen.
 *
 * The functions that draw something only queue a shape or a mesh. There are ten lists for that, and each one has a
 * number of places. Once a frame is over, everything in the lists is drawn, list by list and place by place. In the
 * original a shape is a packet for the PS2's graphics chip, and a list is a chain of them. Here the port's renderer
 * draws them. */
#ifndef GAME_DRAW_H
#define GAME_DRAW_H

#ifdef __cplusplus
extern "C" {
#endif

#include "bindings/drawing.h"
#include "godhand/cScrSpriteDraw.h"

/* The top line of the screen, counted from the top line that the graphics chip can draw, and the height of the screen
 * as a part of a television's 480 lines. func_0030B870 sets both for each picture. */
extern int D_00586B80;
extern float D_00586B88;

/* What is waiting in one of the lists. */
typedef struct Queued {
    struct Queued* next; /* in the same place of the list */
    void (*draw)(const struct Queued* self);
} Queued;

/* Queues something in one of the lists, 0 to 9. A higher priority is drawn earlier, and so is what was queued later
 * with the same priority. Its memory has to stay until the next frame has begun. */
void Game_Queue(Queued* item, int list, unsigned int priority);

/* Two triangles that share a side. It takes up a part of the memory that the original's packet has. The game's code can
 * still change the packet's value for the chip's register TEST after it was queued, so that value is at its old place.
 * It says which pixels are drawn, by their opacity and depth. */
typedef struct Shape {
    Queued head;
    const void* image; /* the file with its texture, a picture's colours, or NULL */
    short width;       /* a picture's size, or 0 if it's a file */
    short height;
    unsigned char blend; /* DRAW_REPLACE and so on */
    unsigned char isSmooth;
    unsigned char repeatsAcross;
    unsigned char repeatsDown;
    char unused[0x20 - 0x14];
    unsigned long long test; /* 0x20 */
    DrawCorner corners[4];
} Shape; /* 0x88 */

/* The same as Game_Queue, for a shape. */
void Game_QueueShape(Shape* shape, int list, unsigned int priority);

/* Sets a corner of a shape to a place on the screen: x, y and a depth from 0 to 0xFFFF, where 0 is the farthest. The
 * texture goes from 0 to 1. */
void Game_SetCorner(DrawCorner* corner, const float* place, float u, float v, unsigned int color);

void func_0030D258(void);        /* clear the video memory */
void func_0030CAA0(void);        /* start a new picture */
void func_0031A0E8(char* lists); /* allocate the lists */
void func_0031A338(void* lists); /* empty them */
void func_0031A538(int* lists);  /* draw what's in them */
void func_0015B0C0(void);        /* start using the next frame's memory for packets */

/* Where the game keeps the lists. The port's are in draw.c instead. */
extern char D_00754C80[];

/* Bits of cScrTexCfg.mode that the decompilation doesn't name: places in the texture for each corner instead of a
 * rectangle, at 0x4, a value of the chip's register ALPHA, at 0x38, and one of the register CLAMP, at 0x40. */
enum { TEX_CORNERS = 0x10, TEX_BLEND = 0x40, TEX_CLAMP = 0x80 };
#define TEX_BLEND_VALUE(cfg) (*(unsigned long long*)&(cfg)->unk38[0])
#define TEX_CLAMP_VALUE(cfg) (*(const unsigned long long*)&(cfg)->unk38[8])

/* Gp_draw_polyFT4 (godhand/drawPrim.h) queues a shape with four corners and a texture, which is mixed with what's
 * behind it. The port has it for corners on the screen only. This is where its packet has the value for TEST. */
enum { POLY_FT4_TEST = 0x1A0 / 8 };

#ifdef __cplusplus
}
#endif

#endif
