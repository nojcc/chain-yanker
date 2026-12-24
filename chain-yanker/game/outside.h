/* The parts of the game that the startup and the main loop call but the port
 * doesn't have yet. Each function logs its first call and does nothing.
 * docs/game-code.md says why each one is left out. */
#ifndef GAME_OUTSIDE_H
#define GAME_OUTSIDE_H

/* Objects that are only passed on to these functions. */
typedef struct Outside {
    long long unused[2];
} Outside;
extern Outside D_004664A0, D_005E79D0, D_005E80E0, D_005E8140, D_005FEE00, D_00747470, D_00754C80;

void func_002B4A50(void* movie);
void func_002B4BC0(void* movie);
void func_0030CAA0(void);
void func_0031A538(void* packets);
void func_0031A338(void* packets);
void func_00150AA8(void* debug);
void func_002BDBD0(void* vibration);
void func_002BE200(void* pads);
void func_00307388(void* fade);
void cSnd_update(void* sound);

#endif
