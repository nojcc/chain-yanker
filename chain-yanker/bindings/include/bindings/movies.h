/* CRI's player for movies. bindings/cri.h declares its functions. */
#ifndef BINDINGS_MOVIES_H
#define BINDINGS_MOVIES_H

/* The only layout of pixels that the game asks for, with 32 bits each. The PS2 makes them in blocks,
 * as its image processor does. The port makes rows from the top left on, as wide as the limits. */
enum { MOVIE_LAYOUT = 0x11 };

/* What a new player should be able to do, for func_00343E28. */
typedef struct MovieLimits {
    int kind;
    int rate; /* bits a second */
    int width;
    int height;
    int pictures; /* how many there's memory for */
    int streams;
    int memory; /* 0 if the library should get its own */
    int memorySize;
    int layout;
    int unk24[3];
} MovieLimits;

/* What func_003447A8 says about a picture. The game reads it by these offsets. */
typedef struct MoviePicture {
    unsigned int address; /* 0x00 the PS2's address of the pixels, or 0 if there's no new picture */
    int id;               /* 0x04 for mwPlyRelFrm */
    int unk08;
    int width;  /* 0x0C */
    int height; /* 0x10 */
    int unk14[4];
    int number; /* 0x24 counted from 0 */
    int unk28[26];
} MoviePicture; /* 0x90 */

#endif
