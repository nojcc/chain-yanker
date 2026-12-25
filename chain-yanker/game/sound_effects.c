/* Starts a sound effect: cSndSeVoice_Setup, which has no matching code. */
#include <math.h>
#include <stddef.h>
#include <stdint.h>

#include "game/decomp.h"
#include "game/sound.h"
#include "godhand/SndEntry.h"
#include "godhand/gameWork.h"

enum { BANK_SYSTEM = 0, BANK_PLAYER = 3 };

/* Bits of a voice's flags */
enum { VOICE_STARTED = 1, VOICE_CAN_BE_STOPPED = 4, VOICE_KEEPS_WAITING = 8 };

/* The bit of the flags that a caller gives, for an effect with a direction but a fixed distance */
enum { FIXED_DISTANCE = 0x20000 };

/* Which of the distance and the direction an effect follows */
enum { FOLLOW_NONE = 0, FOLLOW_DISTANCE = 1, FOLLOW_DIRECTION = 3 };

unsigned int irand(void);

/* The part of an effect's entry that only the game uses, from 0x20 */
typedef struct Options {
    unsigned char flags;
    unsigned char choices; /* how many effects after this one can take its place */
    unsigned char pause;   /* frames before the same effect plays again */
    unsigned char others;  /* how many other choices play before the same one does */
    unsigned char placeFlags;
    unsigned char slowFlags[2];
} Options;

/* Some numbers of the first bank are the player's. */
static int IsPlayers(int number) {
    return (number >= 200 && number <= 232) || number == 234 || number == 238 || number == 239 || number == 242 ||
           number == 243 || number == 248 || number == 249 || number == 265 || number == 267;
}

static float GetDistance(const cSndSeVoice* voice) {
    const cVecQuad* listener = &D_005FEE00.listenPos;
    const float x = voice->pos[0] - listener->x, y = voice->pos[1] - listener->y, z = voice->pos[2] - listener->z;
    return sqrtf(x * x + y * y + z * z);
}

/* Whether the same effect began too short a while ago. If neither has made a sound yet, the
 * closer one plays. */
static int IsTooSoon(cSndSeVoice* voice, short bank, short number, int pause) {
    cSndSeVoice* same = (cSndSeVoice*)func_002CBF78(&D_005FEE00, voice, bank, number, 2, pause);
    if (same == NULL) {
        return 0;
    }
    if (same->flags & VOICE_STARTED) {
        return 1;
    }
    if (same->delay != voice->delay) {
        return 0;
    }
    if (GetDistance(voice) < GetDistance(same)) {
        cSndSeVoice_Unlink(same);
        return 0;
    }
    return 1;
}

/* Takes the next choice after those that were played a short while ago. */
static short ChooseOther(const cSndSeVoice* voice, short bank, short first, short number, const Options* options) {
    /* It's only compared with others. */
    const int object = (int)(uintptr_t)voice->obj;
    const short last = (short)(first + options->choices);
    int i;
    for (i = 0; i < options->choices; i++) {
        if (func_002CBD10(&D_005FEE00, bank, number, object, first, last, options->others) != 1) {
            cSnd_SeRecentPush(&D_005FEE00, bank, number, object);
            break;
        }
        number++;
        if (number > last) {
            number = first;
        }
    }
    return number;
}

int cSndSeVoice_Setup(cSndSeVoice* voice, short bank, short number, int flags, int delay) {
    SndEntryParam effect;
    const Options* options = (const Options*)((const char*)&effect + 0x20);
    signed char follow;

    if (bank == BANK_SYSTEM && IsPlayers(number)) {
        bank = BANK_PLAYER;
        number = (short)(number - 200);
    }
    voice->handle = 0;
    if (cSnd_SeCheckParam(voice, bank, number, &effect) == -1) {
        return 0;
    }
    if (options->choices != 0) {
        const Options asked = *options;
        const short first = number;
        number = (short)(first + irand() % (asked.choices + 1u));
        if (cSnd_SeCheckParam(voice, bank, number, &effect) == -1) {
            return 0;
        }
        if (asked.others != 0) {
            number = ChooseOther(voice, bank, first, number, &asked);
        }
    }
    if (options->pause != 0 && IsTooSoon(voice, bank, number, options->pause)) {
        return 0;
    }

    follow = ((const signed char*)&effect)[9];
    if (flags & FIXED_DISTANCE) {
        voice->kind = follow != FOLLOW_NONE ? FOLLOW_DIRECTION : FOLLOW_NONE;
    } else if (SdeSystemOutModeGet() != 0) {
        if (follow == 0 || follow == 1) {
            voice->kind = FOLLOW_NONE;
        } else if (follow == 3 && voice->kind != FOLLOW_NONE) {
            voice->kind = FOLLOW_DISTANCE;
        }
    }
    if (options->flags & 0x80) {
        voice->flags |= VOICE_CAN_BE_STOPPED;
    }
    if (D_007474A0.flags5E4 & 0x40) {
        voice->flags |= VOICE_KEEPS_WAITING;
    }
    voice->key0 = bank;
    voice->key1 = number;
    voice->stateFlags = (unsigned int)flags | options->flags | (unsigned int)options->placeFlags << 8;
    voice->optFlags = options->slowFlags[0] | (unsigned int)options->slowFlags[1] << 8;
    if (voice->optFlags & 6) {
        voice->optFlags |= 1;
    }
    voice->delay = delay;
    voice->handle = SdeSndIdNew();
    cSndSeVoice_Link(voice);
    return voice->handle;
}
