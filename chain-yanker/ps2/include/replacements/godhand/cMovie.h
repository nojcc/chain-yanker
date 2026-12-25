/* Replaces the decompilation's godhand/cMovie.h. A track's player and the heap that a block
 * came from are pointers, so both structs are larger here than on the PS2.
 *
 * docs/pointers.csv has the evidence for the corrected fields. */
#ifndef GODHAND_CMOVIE_H
#define GODHAND_CMOVIE_H

#define MOVIE_TRACK_NUM 3
#define MOVIE_SYS_PLAYING 0x2000 /* bit of D_00747A84 */

/* Bits of cMovieTrack.flags. The sign bit asks for the buffer at fxbuf. */
#define MOVIE_TRACK_STREAM 0x01 /* draw the picture */
#define MOVIE_TRACK_IMAGE 0x08  /* copy it to img first */
#define MOVIE_TRACK_LUMI 0x10
#define MOVIE_TRACK_TEXIMG 0x40 /* img has a texture's header */

/* One movie that plays: its player, the memory it has, and how it's set up. */
typedef struct cMovieTrack {
    struct MwsfHn* handle; /* 0 while the track is free */
    void* buf04;
    void* work;   /* what the player says about the picture: a MoviePicture */
    void* stm[2]; /* the packets that draw it, for frames with an even and an odd number */
    void* img;
    int cell18; /* the PS2 address of the pixels to draw */
    short w;    /* the picture's size */
    short h;
    char unk20[8]; /* a MoviePlace (game/movie.h) */
    int f28;       /* how the player should arrange the pixels */
    int f2C;
    int f30;
    int f34; /* bits a second */
    int f38; /* how many pictures there's memory for */
    int flags;
    short lumi0;
    short lumi1;
    char unk44[0x14]; /* a MovieVolume (game/movie.h) */
    int id58;         /* the player's number for the picture */
    int id5C;         /* and for the one before, which it gets back */
    int unk60;        /* 1 to stop, 2 once it has */
    char unk64[0x40]; /* the file's name */
    int status;       /* the last mwPlyGetStat result */
    void* fxbuf;      /* only when flags < 0 */
} cMovieTrack;

extern cMovieTrack D_005E7E30[MOVIE_TRACK_NUM];

extern void ResHolder_release(cMovieTrack* track);
void FreeResourceNode_2D3710(cMovieTrack* track);
void func_002D42E0(cMovieTrack* track);
int func_002D4210(cMovieTrack* track);
void cMovieTrack_stop(cMovieTrack* track);

static __inline__ unsigned char cMovieTrack_inUse(cMovieTrack* t) {
    return t->handle != 0;
}

#define MOVIE_ALLOC_NUM 64

/* A block of memory that the player has. */
typedef struct cMovieAlloc {
    void* mem;          /* 0 while the slot is free */
    struct cHeap* heap; /* the heap it came from */
} cMovieAlloc;

/* The movie manager, D_005E79D0. */
typedef struct cMovie {
    cMovieTrack* track;
    int player[MOVIE_TRACK_NUM]; /* the number of the movie on each track, 0 when none */
    int count;                   /* the last number func_002B4F78 gave out */
    unsigned char unk14;         /* 1 while a track has a player */
    char pad15[3];
    unsigned int busyMask; /* bit n is set while track n plays a movie with MOVIE_CLIP_LOCK_PAD */
    cMovieAlloc alloc[MOVIE_ALLOC_NUM];
} cMovie;

extern cMovie D_005E79D0;

extern int cMovie_Start(cMovie* self, int id, int arg);
extern void cMovie_haltActive(cMovie* self, unsigned int handle);
extern int cMovie_GetStatus(cMovie* self, unsigned int handle);
extern void cMovie_Stop(cMovie* self, unsigned int handle);
cMovieTrack* func_002B4F98(cMovie* self, unsigned int handle);
void cMovie_stopAllTracks(cMovie* self);
int cMovie_isIdle(cMovie* self);
void MoviePool_init(cMovie* self);
void func_002B4A30(cMovie* self);

extern volatile int D_003C3CD4; /* set to 1 when a movie starts */

#define MOVIE_CLIP_LOCK_PAD 0x20 /* flags: the pad is for the movie only */

/* A movie that the game has, and how to play it. */
typedef struct cMovieClip {
    const char* name;
    char unk04[0x28]; /* a MovieSettings (game/movie.h) */
    unsigned int flags;
} cMovieClip;

extern cMovieClip D_005E7BF0[]; /* for Japanese */
extern cMovieClip D_005E7D10[]; /* for every other language */

int func_002B4F38(cMovie* self);
int func_002B4F78(cMovie* self);
int cMovieTrack_start(cMovieTrack* track, const char** clip);

#endif
