/* The game's movies. cMovie starts and stops them, and CRI's player (bindings/movies.h)
 * decodes them. */
#ifndef GAME_MOVIE_H
#define GAME_MOVIE_H

#include "godhand/cMovie.h"

/* Where a movie is on the screen: cMovieTrack.unk20. */
typedef struct MoviePlace {
    short x;
    short y;
    short width;
    short height;
} MoviePlace;

/* Makes the shape that draws the movie in frames with an even or an odd number, except for
 * the address of its pixels, which func_002D4340 puts in before it queues the shape. */
void func_002D45B0(cMovieTrack* track, int odd);
void func_002D4340(cMovieTrack* track);

#endif
