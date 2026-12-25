/* The game's movies. cMovie starts and stops them, and CRI's player (bindings/movies.h)
 * decodes them. */
#ifndef GAME_MOVIE_H
#define GAME_MOVIE_H

#include "godhand/cMovie.h"

/* The lists of movies, D_005E7BF0 and D_005E7D10, have this many. */
enum { MOVIE_CLIP_COUNT = 6 };

/* Where a movie is on the screen: cMovieTrack.unk20. */
typedef struct MoviePlace {
    short x;
    short y;
    short width;
    short height;
} MoviePlace;

/* How loud a movie is, from 0 to 127: cMovieTrack.unk44. */
typedef struct MovieVolume {
    float now;
    float full;
    float part;   /* how much of the full volume to go to */
    float frames; /* how long that takes */
    int unk10;
} MovieVolume;

/* How to play a movie: cMovieClip.unk04. The numbered ones go to a cMovieTrack's fields with
 * the same names. */
typedef struct MovieSettings {
    short width; /* of its pictures */
    short height;
    MoviePlace place;
    int f34;
    int f28;
    int f2C;
    int f30;
    int f38;
    int volume;
    int surroundVolume; /* when the sound is set to surround */
} MovieSettings;

/* Fills the lists of movies, if both arguments say so. */
void func_002B5028(int initialize, int priority);

/* Puts the movie that Game_ChooseMovie asked for first in both lists, which is the one that
 * plays at the start. */
void Game_PlaceChosenMovie(void);

/* Goes on with every movie, and draws the ones that have a picture. */
void func_002B4A50(cMovie* self);

/* Lets the player work, if there's a movie. */
void func_002B4BC0(unsigned char* self);

/* The same for one movie. */
void func_002D3750(cMovieTrack* track);

/* Sets a track up for a movie, one of the lists' entries. Returns 0 if it can't. */
int func_002D3C78(cMovieTrack* track, const char** clip);

/* Makes the packet that draws the movie in frames with an even or an odd number, except for
 * the addresses of its pixels, which func_002D4340 puts in before it queues the packet. */
void func_002D45B0(cMovieTrack* track, int odd);
void func_002D4340(cMovieTrack* track);

#endif
