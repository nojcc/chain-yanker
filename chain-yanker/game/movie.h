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

void func_002B5028(int initialize, int priority); /* fill the lists of movies */
void func_002B4A50(cMovie* self);                 /* go on with every movie */
void func_002B4BC0(unsigned char* self);          /* let the player work, if there's a movie */

/* Makes the shape that draws the movie in frames with an even or an odd number, except for
 * the address of its pixels, which func_002D4340 puts in before it queues the shape. */
void func_002D45B0(cMovieTrack* track, int odd);
void func_002D4340(cMovieTrack* track);

#endif
