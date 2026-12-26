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
enum { DRAW_REPLACE, DRAW_MIX, DRAW_ADD, DRAW_TAKE_AWAY, DRAW_BRIGHTEN, DRAW_CONTRAST, DRAW_ADD_BEHIND };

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

/* Which parts of a mesh are drawn, by how their opacity compares with a limit, and whether they hide what is farther
 * away. Without a limit it's 0. */
enum {
    DRAW_SOLID_HIDES,   /* all are drawn, but only what is above the limit hides anything */
    DRAW_SOLID_ONLY,    /* only what is above the limit is drawn */
    DRAW_NOTHING_HIDDEN /* all are drawn and hide nothing */
};

/* How a mesh is drawn. ps2host/drawing.h explains the matrix, the tint, the movement of its textures and the fog. */
typedef struct DrawMeshStyle {
    float matrix[16];
    float tint[4];
    float move[2];
    float fogStart, fogEnd;
    unsigned int fogColor;
    int blend;
    int parts;
    int limit;
} DrawMeshStyle;

/* Draws a mesh of one of the game's models: the header of its triangles in memory, and the pack of textures they
 * use. The first time makes both, so they have to stay as they are until Draw_FreeMeshes. Draw_PrepareMesh only makes
 * them. */
void Draw_PrepareMesh(const void* mesh, const void* textures);
void Draw_Mesh(const void* mesh, const void* textures, const DrawMeshStyle* style);

/* The light on a mesh that bends, in the order of red, green and blue. */
typedef struct DrawLights {
    float directions[3][3]; /* that each light shines in */
    float colors[3][3];
    float everywhere[3];
} DrawLights;

/* The same for a mesh that bends. Each bone has a matrix, and the style's comes after them. Without lights, the mesh
 * keeps its own colors. */
void Draw_BendingMesh(const void* mesh, const void* textures, const DrawMeshStyle* style, const float* bones,
                      int boneCount, const DrawLights* lights);

/* Forgets every mesh and their textures. */
void Draw_FreeMeshes(void);

#ifdef __cplusplus
}
#endif

#endif
