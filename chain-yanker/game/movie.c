/* The parts of the game's movie code that the decompilation has no C for: the lists of
 * movies, and what happens to a movie each frame.
 *
 * CRI's player gives the picture as columns that are 16 pixels wide. The packet copies them
 * to video memory one by one, next to each other, and then draws a rectangle with that
 * texture. */
#include "game/movie.h"

#include <stddef.h>

#include "bindings/kernel.h"
#include "bindings/movies.h"
#include "bindings/vu0.h"
#include "game/data.h"
#include "game/decomp.h"
#include "game/draw.h"
#include "game/game.h"
#include "game/packet.h"
#include "game/text.h"
#include "godhand/gameWork.h"

_Static_assert(sizeof(MoviePlace) == sizeof(((cMovieTrack*)0)->unk20) &&
                   sizeof(MovieVolume) == sizeof(((cMovieTrack*)0)->unk44) &&
                   sizeof(MovieSettings) == sizeof(((cMovieClip*)0)->unk04),
               "These take the place of bytes in the structs");

cMovie D_005E79D0;
cMovieTrack D_005E7E30[MOVIE_TRACK_NUM];
cMovieClip D_005E7BF0[MOVIE_CLIP_COUNT];
cMovieClip D_005E7D10[MOVIE_CLIP_COUNT];
volatile int D_003C3CD4;

/* More bits of a movie's flags. */
enum { FLAG_PLAY = 0x02 /* at once, not paused */, FLAG_CAN_SKIP = 0x40000000 };

/* cMovieTrack.unk60 */
enum { STATE_PLAYING, STATE_STOP, STATE_STOPPED };

/* What mwPlyGetStat returns. */
enum { STATUS_FINISHED = 3, STATUS_FAILED = 4 };

/* Start ends a movie from this picture on, counted from 0. */
enum { FIRST_TO_SKIP = 31 };
#define BIT_START 0x800000ll

/* What cMovie_Start sets in flags5E0 for a movie with MOVIE_CLIP_LOCK_PAD. */
#define LOCKED 0xFD800000u

/* The rectangle's depth, which is in front of everything else. */
#define DEPTH 65500.0f

/* The parts of a packet, in bytes: the start, one for each column, and the rest. */
enum { COLUMN_WIDTH = 16, PACKET_START = 0x40, PACKET_COLUMN = 0x60, COLUMN_TAG = 0x50, PACKET_REST = 0x120 };

/* The list for the packet. */
enum { LIST_MOVIE = 6 };

void* func_002B48F0(void* self);
void* func_002D36E8(void* track);
int func_002D3D88(cMovieTrack* track);
int func_002D4248(cMovieTrack* track);
int func_002D42B0(cMovieTrack* track);
int func_00309D40(int n);
int Tim2CalcBufWidth(unsigned int psm, int w);
int SdeSystemOutModeGet(void);
void func_0031A650(void* lists, int list, unsigned int priority, void* first, void* last);

static MoviePlace* Place(cMovieTrack* track) {
    return (MoviePlace*)(void*)track->unk20;
}

static MovieVolume* Volume(cMovieTrack* track) {
    return (MovieVolume*)(void*)track->unk44;
}

static void SetClip(cMovieClip* clip, const char* name, int width, int rate, int volume, int surroundVolume,
                    unsigned int flags) {
    MovieSettings* settings = (MovieSettings*)(void*)clip->unk04;
    const MovieSettings values = {
        (short)width, 448,           {0, 0, (short)D_003C1180, (short)D_003C118C}, rate, MOVIE_LAYOUT_COLUMNS, 1, 2, 3,
        volume,       surroundVolume};
    clip->name = name;
    *settings = values;
    clip->flags = flags;
}

/* The movies in a list: the one at the start, the credits, and four that a menu has, of which
 * the credits are the first. Only the credits' name depends on the language. */
static void FillList(cMovieClip* clips, const char* credits) {
    const unsigned int play = MOVIE_TRACK_STREAM | FLAG_PLAY | MOVIE_CLIP_LOCK_PAD;
    const unsigned int show = MOVIE_TRACK_STREAM | MOVIE_CLIP_LOCK_PAD | FLAG_CAN_SKIP;
    SetClip(&clips[0], D_0044B290, 640, 0x600000, 0x7F, 0x50, play | FLAG_CAN_SKIP);
    SetClip(&clips[1], credits, 512, 0x800000, 0x7F, 0x50, play);
    SetClip(&clips[2], credits, 512, 0x800000, 0x50, 0x3C, show);
    SetClip(&clips[3], D_0044B2B8, 512, 0x600000, 0x50, 0x3C, show);
    SetClip(&clips[4], D_0044B2D0, 512, 0x600000, 0x50, 0x3C, show);
    SetClip(&clips[5], D_0044B2E0, 512, 0x600000, 0x50, 0x3C, show);
}

static void FillLists(void) {
    FillList(D_005E7BF0, D_0044B2A8);
    FillList(D_005E7D10, D_0044B2F0);
}

void func_002B5028(int initialize, int priority) {
    int i;
    if (priority != 0xFFFF || !initialize) {
        return;
    }
    func_002B48F0(&D_005E79D0);
    FillLists();
    for (i = 0; i < MOVIE_TRACK_NUM; i++) {
        func_002D36E8(&D_005E7E30[i]);
    }
}

static int sChosen = 1;

void Game_ChooseMovie(int number) {
    sChosen = number;
}

void Game_PlaceChosenMovie(void) {
    FillLists();
    if (sChosen > 1) {
        /* Both lists have the same movies, except for the credits. */
        cMovieClip chosen = sChosen == GAME_MOVIE_COUNT ? D_005E7BF0[2] : D_005E7D10[sChosen];
        chosen.flags |= FLAG_PLAY;
        D_005E7BF0[0] = D_005E7D10[0] = chosen;
    }
}

int func_002D3C78(cMovieTrack* track, const char** name) {
    const cMovieClip* clip = (const cMovieClip*)(const void*)name;
    const MovieSettings* settings = (const MovieSettings*)(const void*)clip->unk04;
    MovieVolume* volume = Volume(track);
    track->w = settings->width;
    track->h = settings->height;
    *Place(track) = settings->place;
    track->f28 = settings->f28;
    track->f2C = settings->f2C;
    track->f30 = settings->f30;
    track->f34 = settings->f34;
    track->f38 = settings->f38;
    volume->now = (float)(SdeSystemOutModeGet() == 2 ? settings->surroundVolume : settings->volume);
    volume->full = volume->now;
    volume->part = 1.0f;
    volume->frames = 0.0f;
    track->flags = (int)clip->flags;
    track->id58 = track->id5C = -1;
    if (!func_002D3D88(track)) {
        return 0;
    }
    track->unk60 = STATE_PLAYING;
    if (!(track->flags & FLAG_PLAY)) {
        func_00345F48(track->handle, 1);
    }
    return 1;
}

/* The two corners of the picture on the screen, as the graphics chip takes them. */
static void FindCorners(cMovieTrack* track, int corners[2][4]) {
    const MoviePlace* place = Place(track);
    const float left = place->x, top = place->y;
    _Alignas(16) float corner[2][4] = {
        {left, top, DEPTH, 1.0f}, {(float)(place->x + place->width), (float)(place->y + place->height), DEPTH, 1.0f}};
    int i;
    for (i = 0; i < 2; i++) {
        sceVu0FTOI4Vector(corners[i], corner[i]);
        corners[i][0] += (GS_WINDOW_CENTER - D_003C1180 / 2) << 4;
        corners[i][1] += D_00586B80 << 4;
    }
}

static u64 PackCorner(const int* corner) {
    return GS_SET_XYZ(corner[0], corner[1], corner[2] >> 4);
}

/* A column's size, in units of 16 bytes. */
static unsigned int ColumnSize(const cMovieTrack* track) {
    return (unsigned int)track->h * COLUMN_WIDTH * 4 / 16;
}

/* The tag in a packet that sends a column's pixels. */
static u64* ColumnTag(char* packet, int column) {
    return (u64*)(void*)(packet + PACKET_START + column * PACKET_COLUMN + COLUMN_TAG);
}

/* The original has another way for a layout with half as many lines, which no movie uses. */
void func_002D45B0(cMovieTrack* track, int odd) {
    char* const packet = track->stm[odd & 1];
    u64* p = (u64*)(void*)packet;
    const int columns = track->w / COLUMN_WIDTH;
    const unsigned int size = ColumnSize(track);
    const u64 bufferWidth = (u64)Tim2CalcBufWidth(0, track->w);
    _Alignas(16) int corners[2][4];
    int i;
    FindCorners(track, corners);
    p[0] = DMA_CNT | 3;
    p[1] = WORDS(VIF_FLUSH, VIF_DIRECT | 3);
    p[2] = GIF_ONE_REGISTER | GIF_LAST | 2;
    p[3] = ANY_REGISTER;
    p[4] = (u64)D_003C11AC << 32 | bufferWidth << 48;
    p[5] = GS_BITBLTBUF;
    p[6] = WORDS(COLUMN_WIDTH, track->h);
    p[7] = GS_TRXREG;
    for (i = 0; i < columns; i++) {
        p = (u64*)(void*)(packet + PACKET_START + i * PACKET_COLUMN);
        p[0] = DMA_CNT | 4;
        p[1] = WORDS(VIF_FLUSH, VIF_DIRECT | 4);
        p[2] = GIF_ONE_REGISTER | GIF_LAST | 2;
        p[3] = ANY_REGISTER;
        p[4] = (u64)(i * COLUMN_WIDTH) << 32;
        p[5] = GS_TRXPOS;
        p[6] = 0;
        p[7] = GS_TRXDIR;
        p[8] = GIF_IMAGE | GIF_LAST | size;
        p[9] = 0;
        p[10] = DMA_REF | size;
        p[11] = WORDS(0, VIF_DIRECT | size);
    }
    p = (u64*)(void*)(packet + PACKET_START + columns * PACKET_COLUMN);
    p[0] = DMA_CNT | 2;
    p[1] = WORDS(0, VIF_DIRECT | 2);
    p[2] = GIF_ONE_REGISTER | GIF_LAST | 1;
    p[3] = ANY_REGISTER;
    p[4] = GS_TEXFLUSH_DATA;
    p[5] = GS_TEXFLUSH;
    p[6] = DMA_CNT | 14;
    p[7] = WORDS(VIF_FLUSH, VIF_DIRECT | 14);
    p[8] = GIF_ONE_REGISTER | 7;
    p[9] = ANY_REGISTER;
    p[10] = GS_TEXFLUSH_DATA;
    p[11] = GS_TEXFLUSH;
    p[12] = GS_SET_ALPHA(0, 1, 0, 1, 0);
    p[13] = GS_ALPHA_1;
    p[14] = GS_SET_TEST(1, 6, 0, 0, 0, 0, 1, GS_ZTST_ALWAYS);
    p[15] = GS_TEST_1;
    p[16] = GS_SET_CLAMP(1, 1, 0, 0, 0, 0);
    p[17] = GS_CLAMP_1;
    p[18] =
        GS_SET_TEX0(D_003C11AC, bufferWidth, 0, func_00309D40(track->w), func_00309D40(track->h), 1, 0, 0, 0, 0, 0, 0);
    p[19] = GS_TEX0_1;
    p[20] = 1 << 5 | 1 << 6; /* smooth when it's larger and when it's smaller */
    p[21] = GS_TEX1_1;
    p[22] = 0x8000;
    p[23] = GS_TEXA;
    p[24] = GIF_ONE_REGISTER | GIF_SHAPE(SPRITE | TEXTURED | BLENDED | IN_PIXELS) | GIF_LAST | 5;
    p[25] = ANY_REGISTER;
    p[26] = 0x80808080 | 1ull << 32;
    p[27] = GS_RGBAQ;
    p[28] = GS_SET_UV(0, 0);
    p[29] = GS_UV;
    p[30] = PackCorner(corners[0]);
    p[31] = GS_XYZ3;
    p[32] = GS_SET_UV(track->w << 4, track->h << 4);
    p[33] = GS_UV;
    p[34] = PackCorner(corners[1]);
    p[35] = GS_XYZ2;
    p[36] = DMA_END;
    p[37] = WORDS(VIF_FLUSH, 0);
}

void func_002D4340(cMovieTrack* track) {
    char* const packet = track->stm[D_007474A0.frame & 1];
    const int columns = track->w / COLUMN_WIDTH;
    const unsigned int size = ColumnSize(track);
    _Alignas(16) int corners[2][4];
    int i;
    if (track->cell18 == 0) {
        return;
    }
    for (i = 0; i < columns; i++) {
        ColumnTag(packet, i)[0] = WORDS(DMA_REF | size, (unsigned int)track->cell18 + (unsigned int)i * size * 16);
    }
    FindCorners(track, corners);
    func_0031A650(D_00754C80, LIST_MOVIE, (unsigned int)(0x400 - (corners[0][2] >> 8)) & 0xFFF, packet,
                  packet + PACKET_START + columns * PACKET_COLUMN + PACKET_REST);
}

/* Takes the player's next picture, if it has one, and draws the last one that it gave.
 *
 * The original has other ways to get at the pixels too, for layouts and flags that no movie
 * uses: it converts or copies them to img first. */
static void ShowPicture(cMovieTrack* track) {
    const MoviePicture* picture = track->work;
    func_002D4248(track);
    if (picture->address != 0) {
        track->cell18 = (int)picture->address;
    }
    if (track->flags & MOVIE_TRACK_STREAM) {
        func_002D4340(track);
    }
    if (track->status == STATUS_FINISHED && picture->address == 0) {
        track->unk60 = STATE_STOP;
    }
}

static void UpdateVolume(cMovieTrack* track) {
    MovieVolume* volume = Volume(track);
    if (volume->frames > 0.0f) {
        volume->now -= (volume->now - volume->full * volume->part) / volume->frames;
        volume->frames -= 1.0f;
    } else {
        volume->now = volume->full * volume->part;
    }
    if (track->handle != NULL) {
        mwPlySetOutVol(track->handle, D_003F2060[(int)volume->now]);
    }
}

void func_002D3750(cMovieTrack* track) {
    if (!cMovieTrack_inUse(track)) {
        return;
    }
    if ((track->flags & FLAG_CAN_SKIP) && func_002D42B0(track) >= FIRST_TO_SKIP && (D_007474A0.trg & BIT_START)) {
        func_002D42E0(track);
    }
    track->status = mwPlyGetStat(track->handle);
    if (track->status == STATUS_FAILED) {
        track->unk60 = STATE_STOP;
    }
    printf_2E0DA8(0x20, 0x20, 0, 2,
                  track->work == NULL                                ? D_0044D160
                  : ((const MoviePicture*)track->work)->address != 0 ? D_0044D170
                                                                     : D_0044D178);
    switch (track->unk60) {
    case STATE_PLAYING:
        ShowPicture(track);
        break;
    case STATE_STOP:
        if (track->handle != NULL) {
            Forward345EE0_345EC8(track->handle, 0, 0, 0);
        }
        track->unk60 = STATE_STOPPED;
        ResHolder_release(track);
        return;
    case STATE_STOPPED:
        ResHolder_release(track);
        return;
    default:
        break;
    }
    UpdateVolume(track);
}

void func_002B4A50(cMovie* self) {
    int i;
    self->unk14 = 0;
    for (i = 0; i < MOVIE_TRACK_NUM; i++) {
        if (cMovieTrack_inUse(&self->track[i])) {
            func_002D3750(&self->track[i]);
            self->unk14 = 1;
        } else if (self->player[i] != 0) {
            self->player[i] = 0;
            if (self->busyMask != 0) {
                self->busyMask &= ~(1u << i);
                if (self->busyMask == 0) {
                    D_007474A0.flags5E0 &= ~LOCKED;
                }
            }
        }
    }
}
