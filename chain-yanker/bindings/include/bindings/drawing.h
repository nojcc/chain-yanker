/* Drawing for the game's code. The library's renderer does it: ps2host/drawing.h explains what the parts of a style
 * mean, and a picture's places. */
#ifndef BINDINGS_DRAWING_H
#define BINDINGS_DRAWING_H

#ifdef __cplusplus
extern "C" {
#endif

typedef struct DrawCorner {
    float x, y;
    float depth; /* from 0, the farthest, to 1 */
    float u, v;
    unsigned int color;
} DrawCorner;

/* How a shape's colour changes the picture. */
enum { DRAW_REPLACE, DRAW_MIX, DRAW_ADD, DRAW_TAKE_AWAY };

/* Tests of a pixel's opacity and depth have the numbers of the PS2's graphics chip. */
enum { DRAW_ANY_OPACITY = 1, DRAW_ANY_DEPTH = 1 };

typedef struct DrawStyle {
    int texture; /* from one of the functions below, or 0 for none */
    int isSmooth;
    int repeatsAcross, repeatsDown;
    int blend;
    int opacityTest, opacity;
    int depthTest;
    int keepsSides;
} DrawStyle;

void Draw_StartPicture(int width, int height, unsigned int color);
void Draw_Shape(const DrawCorner* corners, int count, const DrawStyle* style);
void Draw_ShowPicture(void);

/* These return the texture with what is in memory now: a file in any of the formats in docs/images.md, or rows of
 * colours. If there's no such texture yet, they make it. A texture that isn't used for a while is freed. They return 0,
 * after logging why, if there can't be one. */
int Draw_FindTexture(const void* file);
int Draw_FindPicture(const void* colors, int width, int height);

/* Frees all of these textures. */
void Draw_FreeTextures(void);

#ifdef __cplusplus
}
#endif

#endif
