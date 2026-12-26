/* The parts of the game's movie code that the decompilation has no C for: the lists of
 * movies, and what happens to a movie each frame. */
#include "game/movie.h"

#include <stddef.h>

#include "bindings/cri.h"
#include "bindings/kernel.h"
#include "bindings/movies.h"
#include "bindings/vu0.h"
#include "game/data.h"
#include "game/draw.h"
#include "game/game.h"
#include "game/text.h"
#include "godhand/gameWork.h"
#include "godhand/gsPacket.h"
#include "ps2/libc.h"

_Static_assert(sizeof(MoviePlace) == sizeof(((cMovieTrack*)0)->unk20) &&
                   sizeof(MovieVolume) == sizeof(((cMovieTrack*)0)->unk44) &&
                   sizeof(MovieSettings) == sizeof(((cMovieClip*)0)->unk04),
               "These take the place of bytes in the structs");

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

/* The picture's depth, which is in front of everything else, and the list for it. */
enum { DEPTH = 65500, LIST_MOVIE = 6 };

void* func_002B48F0(void* self);
void* func_002D36E8(void* track);
int func_002D3D88(cMovieTrack* track);
int func_002D4248(cMovieTrack* track);
int func_002D42B0(cMovieTrack* track);
int SdeSystemOutModeGet(void);

static MwsfHn* Player(const cMovieTrack* track) {
    return (MwsfHn*)track->handle;
}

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
        (short)width, 448,           {0, 0, (short)D_003C1180, (short)D_003C118C}, rate, MOVIE_LAYOUT, 1, 2, 3,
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
        func_00345F48(Player(track), 1);
    }
    return 1;
}

static Shape* ShapeOf(const cMovieTrack* track, int odd) {
    return (Shape*)track->stm[odd & 1];
}

/* The original has another way for a layout with half as many lines, which no movie uses. */
void func_002D45B0(cMovieTrack* track, int odd) {
    const MoviePlace* place = Place(track);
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
    if (track->handle != 0) {
        mwPlySetOutVol(Player(track), D_003F2060[(int)volume->now]);
    }
}

void func_002D3750(cMovieTrack* track) {
    if (!cMovieTrack_inUse(track)) {
        return;
    }
    if ((track->flags & FLAG_CAN_SKIP) && func_002D42B0(track) >= FIRST_TO_SKIP && (D_007474A0.trg & BIT_START)) {
        func_002D42E0(track);
    }
    track->status = mwPlyGetStat(Player(track));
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
        if (track->handle != 0) {
            Forward345EE0_345EC8(Player(track), 0, 0, 0);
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
