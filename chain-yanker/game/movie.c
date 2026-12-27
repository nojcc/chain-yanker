/* Draws a movie's picture, in place of the packets that the original makes for the graphics chip. */
#include "game/movie.h"

#include "game/draw.h"
#include "godhand/gameWork.h"
#include "godhand/gsPacket.h"
#include "ps2/libc.h"

_Static_assert(sizeof(MoviePlace) == sizeof(((cMovieTrack*)0)->unk20), "This takes the place of bytes in the struct");

/* The picture's depth, which is in front of everything else, and the list for it. */
enum { DEPTH = 65500, LIST_MOVIE = 6 };

static Shape* ShapeOf(const cMovieTrack* track, int odd) {
    return (Shape*)track->stm[odd & 1];
}

/* The original has another way for a layout with half as many lines, which no movie uses. */
void func_002D45B0(cMovieTrack* track, int odd) {
    const MoviePlace* place = (const MoviePlace*)(const void*)track->unk20;
    Shape* shape = ShapeOf(track, odd);
    int i;
    memset(shape, 0, sizeof(*shape));
    shape->width = track->w;
    shape->height = track->h;
    shape->blend = DRAW_MIX;
    shape->isSmooth = 1;
    shape->test = GS_SET_TEST(1, 6, 0, 0, 0, 0, 1, GS_ZTST_ALWAYS); /* only what isn't transparent */
    for (i = 0; i < 4; i++) {
        const int isRight = i & 1, isBottom = i >> 1;
        const float corner[4] = {(float)(place->x + isRight * place->width),
                                 (float)(place->y + isBottom * place->height), (float)DEPTH, 1.0f};
        Game_SetCorner(&shape->corners[i], corner, (float)isRight, (float)isBottom, 0x80808080);
    }
}

void func_002D4340(cMovieTrack* track) {
    Shape* shape = ShapeOf(track, D_007474A0.frame);
    if (track->cell18 != 0) {
        shape->image = (const void*)track->cell18;
        Game_QueueShape(shape, LIST_MOVIE, (unsigned int)(0x400 - (DEPTH >> 8)) & 0xFFF);
    }
}
