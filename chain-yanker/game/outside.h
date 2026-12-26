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

/* func_002A5EC0: what else a room is set up with */
void cNowLoading_executeTask(void* loading);
void cNowLoading_exitTask(void* loading);
int cDataManager_addPinnedData(void* files, int number, void* data);
void func_002BF150(void* screen);
void InitEspWork(void);
void InitEmitterWork(void);
void func_002A6C78(struct cGame* game);
void func_002B8B50(void* collisions);
void func_00305A68(void* effects);
void func_002993A0(void* texts);
void func_001509A0(void* packets);
void cHookList_callAll(void* screen);
void func_001FDF88(void* damage);
void func_00134690(void* solids);
void func_002A71B0(void);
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
void cSnd_BgmStageChange(struct cSnd* sound);

/* A method of the player's camera */
void cCamera_stepState(void* camera);

/* func_002A67D0: what else a room ends with */
void func_00305B90(void* effects);
void func_002C0038(void* checkpoint);
void func_002BF948(void* checkpoint);
void func_00296350(void* event);
void func_002BE818(void* modules);
void func_0030F8B0(void);
void InitZeroAndSetup_12E800(void* ground);
void cPlayer_resetWorkRecords(void* screen);
void Tramp_func_0015FF10_001612A8_1612A8(void* menus);
void SlotOwner_freeSlots(void* places);
void func_001FE748(void* files);
void cDataManager_clear(void* files);
void InitPools_1FDFA8(void* damage);
void RecPool_dispatchUsed(void* collisions);
int arrayFree(void* collisions);

#endif
