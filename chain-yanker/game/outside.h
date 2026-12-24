/* The parts of the game that the startup and the main loop call but the port
 * doesn't have yet. Each function logs its first call and does nothing.
 * docs/game-code.md says why each one is left out. */
#ifndef GAME_OUTSIDE_H
#define GAME_OUTSIDE_H

/* Objects that are only passed on to these functions. */
typedef struct Outside {
    long long unused[2];
} Outside;
extern Outside D_003BD930, D_005E79D0, D_005E80E0, D_005FEE00;
extern Outside* D_003C2648;

struct cCoreSave;
struct cScenario;
struct cVec;

void func_002B4A50(void* movie);
void func_002B4BC0(void* movie);
void func_002BDBD0(void* vibration);
void cSnd_update(void* sound);
int cSnd_SeCall_2CB8A0(void* sound, int bank, short number, short key, short volume, unsigned int id, int arg);
void cSnd_BgmEventSet(void* sound, int request, int a, int b);
void cSnd_BgmEventStart(void* sound, int request, int a, int b);
void cSnd_BgmEventFade(void* sound, int request, float frames, float a, float b);
void cCoreSave_gameInit(struct cCoreSave* save);
void cSaveLoad_openLoad(void* card);
void cSubScr_SubScrOn(void* screen, int id, unsigned char a, unsigned char b);
void cScenario_beginRoomJump_2C4548(struct cScenario* scenario, unsigned short room, const struct cVec* place,
                                    float angle, unsigned char a, unsigned int b, unsigned char c);

#endif
