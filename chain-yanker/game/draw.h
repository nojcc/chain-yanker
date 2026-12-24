/* The way from the game's drawing code to the screen. */
#ifndef GAME_DRAW_H
#define GAME_DRAW_H

#ifdef __cplusplus
extern "C" {
#endif

/* The lists of packets for each frame. A list has a chain for the frame that is being
 * sent and one for the frame that is being made, and func_0031A650 adds to them. */
enum { PACKET_LISTS_SIZE = 0xB60 };
extern char D_00754C80[PACKET_LISTS_SIZE];

/* The debug text's font, in video memory, in units of 64 words. */
enum { FONT_IMAGE = 0x3F00, FONT_PALETTE = 0x3FF0 };

/* Gives the graphics library the memory that packets are made in. */
void Game_AddPacketMemory(void);

/* Copies a TIM2 image to video memory, through the game's packets, and selects it as
 * the texture to draw with. Returns 0, and does nothing, if it isn't an image that
 * the game's code can read. */
int Game_LoadTexture(void* file, unsigned int size, int image, int palette);

void func_0030D258(void);        /* clear the video memory */
void func_0030CAA0(void);        /* start a new picture */
void func_0031A0E8(char* lists); /* allocate the lists */
void func_0031A338(void* lists); /* empty the next frame's lists */
void func_0031A538(int* lists);  /* send the last frame's */
void func_0015B0C0(void);        /* start the next frame's packets */

#ifdef __cplusplus
}
#endif

#endif
