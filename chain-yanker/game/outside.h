/* The parts of the game that its code in the port calls but the port doesn't have yet. Each function logs its first
 * call and does nothing. docs/left-out.md lists all of them. This declares the ones that the port's own code calls. */
#ifndef GAME_OUTSIDE_H
#define GAME_OUTSIDE_H

struct cCoreSave;
struct cGame;
struct cScenario;
struct cSeData;
struct cSnd;
struct cVec;

int cSeData_PrepareDecode(struct cSeData* d);

/* The title screen */
void cCoreSave_gameInit(struct cCoreSave* save);
void cSaveLoad_openLoad(void* screen);
void cScenario_beginRoomJump_2C4548(struct cScenario* scenario, unsigned short room, const struct cVec* place,
                                    float angle, unsigned char a, unsigned int b, unsigned char c);

/* func_002A5EC0: what else a room is set up with */
void cNowLoading_executeTask(void* loading);
void cNowLoading_exitTask(void* loading);
int cDataManager_addPinnedData(void* files, int number, void* data);
void ForwardVtableCall_138210(void* camera);
void func_002BF150(void* screen);
void InitEspWork(void);
void InitEmitterWork(void);
void func_002A6C78(struct cGame* game);
void func_002B8B50(void* collisions);
void func_00305A68(void* effects);
void func_002993A0(void* texts);
void func_002D6F40(void* lights);
void func_001509A0(void* packets);
void cHookList_callAll(void* screen);
void func_001FDF88(void* damage);
void func_00134690(void* solids);
void func_002A71B0(void);
void func_0031D1B0(void);
void func_0012E670(void* ground);
void func_00307A60(void* hidden);
void func_0031C4E0(void);
void func_002BF8F8(void* checkpoint);
int func_00150C10(void* textures, void* data, int mode);
void func_0015FEE0(void* menus);
void func_00299860(void);
void cFont_setMessageTextures(void* font);
void cMessage_initWinList(void* messages);
void func_002C0F90(void* places);
void cActionButton_resetEntries(void* button);
void func_00290230(void* enemies);
void cCoreSave_spawnItems(struct cCoreSave* save);
void cEmSetParam_roomInit(void* list);
void cEmSetParam_setEmData(void* list, const void* data);
void cOmSetParam_setOmData(void* list, const void* data);
int cAreaCamManager_SetData(void* cameras, const void* data);
void func_0031BE78(void* paths);
void func_0031C1D0(void* paths, const void* data);
void cWorldLight_Light_curent_set(void* lights, int number);
void cSnd_BgmStageChange(struct cSnd* sound);

#endif
