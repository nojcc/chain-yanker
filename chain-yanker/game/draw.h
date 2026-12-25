/* The way from the game's drawing code to the screen. */
#ifndef GAME_DRAW_H
#define GAME_DRAW_H

#ifdef __cplusplus
extern "C" {
#endif

#include "godhand/cScrSpriteDraw.h"

/* The buffer that the game draws in, in video memory, in units of 2048 words. Its size is
 * D_003C1180 by D_003C118C pixels. */
enum { DRAWN_PICTURE = 0x70 };

/* The height of the screen as a part of a television's 480 lines. */
extern float D_00586B88;

/* The packet that copies that buffer to the one that's shown. */
extern char D_00752D80[0x1000];

/* How bright its first layer is. 0x80 is as bright as the picture. */
extern int D_003C3CCC;

/* A bit of cScrTexCfg.mode that the decompilation doesn't name, and what it's for: the
 * value of the register ALPHA, at 0x38. */
enum { TEX_BLEND = 0x40 };
#define TEX_BLEND_VALUE(cfg) (*(unsigned long long*)&(cfg)->unk38[0])

/* The lists of packets for each frame. A list has a chain for the frame that is being
 * sent and one for the frame that is being made, and func_0031A650 adds to them. */
enum { PACKET_LISTS_SIZE = 0xB60 };
extern char D_00754C80[PACKET_LISTS_SIZE];

/* The debug text's font, in video memory, in units of 64 words. */
enum { FONT_IMAGE = 0x3F00, FONT_PALETTE = 0x3FF0 };

/* Gives the graphics library the memory that packets are made in. */
void Game_AddPacketMemory(void);

/* Copies a texture from a file to video memory, through the game's packets, and selects
 * it to draw with. Returns 0, and does nothing, if it isn't one that the game's code can
 * read. A T32 texture can only be loaded once, because that puts addresses in the file. */
int Game_LoadTexture(void* file, unsigned int size, int image, int palette);

void func_0030D258(void);        /* clear the video memory */
void func_0030CAA0(void);        /* set up the display, and start a new picture */
void func_0031A0E8(char* lists); /* allocate the lists */
void func_0031A338(void* lists); /* empty the next frame's lists */
void func_0031A538(int* lists);  /* send the last frame's */
void func_0015B0C0(void);        /* start the next frame's packets */

/* Gp_draw_polyFT4 (godhand/drawPrim.h) queues a shape with four corners and a texture, as
 * two triangles that are mixed with what's behind them. The packet also copies the texture
 * from the file to video memory, and its palette. The port has it for corners on the
 * screen only. */
enum { POLY_FT4_TEST = 0x1A0 / 8 }; /* where the packet has the value of the register TEST */

/* Bits of cScrTexCfg.mode for it: a place in the texture for each corner instead of a
 * rectangle, at 0x4, and the value of the register CLAMP, at 0x40. */
enum { TEX_CORNERS = 0x10, TEX_CLAMP = 0x80 };

/* Where a layout's palettes go in video memory, in units of 64 words. */
enum { LAYOUT_PALETTE = 0x1CF0 };

/* A rectangle in one colour. */
void func_0015C928(float x, float y, float z, float width, float height, float angle, unsigned int color,
                   cScrTexCfg* cfg, int list, int priority, int startsInMiddle);

#ifdef __cplusplus
}
#endif

#endif
