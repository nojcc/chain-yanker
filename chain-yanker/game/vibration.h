/* The game's vibration sequences. The system file has a table of them, which starts
 * with their number, 2 bytes, and 2 bytes that nothing reads. An entry of 4 bytes for
 * each follows: how many points it has for the big motor and for the small one, then
 * the number of its first point, 2 bytes. The points are last, 4 bytes each: how strong,
 * a byte that nothing reads, and the frame, 2 bytes. */
#ifndef GAME_VIBRATION_H
#define GAME_VIBRATION_H

/* The one that plays. */
typedef struct PadVibSeq {
    unsigned char* table; /* 0x00 */
    unsigned char* motor; /* 0x04 its entry, or NULL while nothing plays */
    unsigned char* seqA;  /* 0x08 the big motor's points */
    unsigned char* seqB;  /* 0x0C the small motor's */
    unsigned int ready;   /* 0x10 the lowest bit is set once there's a table */
    int number;           /* 0x14 */
    unsigned int flags;   /* 0x18 the lowest bit makes it repeat */
    float speed;          /* 0x1C how many of its frames pass in one of the game's */
    float time;           /* 0x20 */
    unsigned int accum;   /* 0x24 the small motor's strength adds up here, because it's only ever on or off */
} PadVibSeq;
extern PadVibSeq D_005E80E0;

void cPadVib_init(PadVibSeq* self);
void cPadVib_setSeq(PadVibSeq* self, int seq, int flags, float speed);
void cPadVib_stopSeq(PadVibSeq* self);
void func_002BDBD0(PadVibSeq* self); /* play a frame of it, if there's a table */
void func_002BDC00(PadVibSeq* self); /* play a frame of it */

/* Vibrates for a moment, in one of 5 ways. */
void func_0012C348(int unused, unsigned int way);

#endif
