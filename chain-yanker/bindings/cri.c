#include "bindings/cri.h"

#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include <SDL3/SDL_log.h>

#include "copy/files.h"

/* The part of the library that reads files (ADXF). A partition is an AFS archive
 * that files are opened from by number.
 *
 * The PS2 reads in the background and the game waits until a status says it's
 * done. Here every read finishes before the function returns, so the game never
 * finds one still running. */
enum { SECTOR_SIZE = 2048, MAX_HANDLES = 16, MAX_PARTITIONS = 256 };

enum { STATUS_STOPPED = 1, STATUS_READING = 2, STATUS_DONE = 3, STATUS_ERROR = 4 };

enum { ERROR_FAILED = -1, ERROR_PARAMETER = -3 };

typedef struct FileHandle {
    int used;
    int status;
    int position; /* in sectors, like the size */
    int sectors;
    GameFile file;
} FileHandle;

static FileHandle sHandles[MAX_HANDLES];
static GameArchive* sPartitions[MAX_PARTITIONS];

/* The partition loaded last, and how that went. */
static int sPartition = -1;
static int sPartitionStatus = STATUS_STOPPED;

static FileHandle* OpenHandle(const GameFile* file) {
    int i;
    for (i = 0; i < MAX_HANDLES; i++) {
        FileHandle* handle = &sHandles[i];
        if (!handle->used) {
            handle->used = 1;
            handle->status = STATUS_STOPPED;
            handle->position = 0;
            handle->sectors = (int)((file->size + SECTOR_SIZE - 1) / SECTOR_SIZE);
            handle->file = *file;
            return handle;
        }
    }
    SDL_LogError(SDL_LOG_CATEGORY_APPLICATION, "The game has too many files open");
    return NULL;
}

static int FindPartitionFile(int partition, int index, GameFile* file) {
    if (partition >= 0 && partition < MAX_PARTITIONS && sPartitions[partition] != NULL &&
        Copy_FindArchiveFile(sPartitions[partition], index, file)) {
        return 1;
    }
    SDL_LogError(SDL_LOG_CATEGORY_APPLICATION, "The game asked for file %d of partition %d, which doesn't exist", index,
                 partition);
    return 0;
}

static int LoadPartition(int partition, const GameFile* file) {
    GameArchive* archive;
    sPartition = -1;
    sPartitionStatus = STATUS_ERROR;
    if (partition < 0 || partition >= MAX_PARTITIONS) {
        return ERROR_PARAMETER;
    }
    sPartition = partition;
    archive = file != NULL ? Copy_OpenArchive(file) : NULL;
    if (archive == NULL) {
        return ERROR_FAILED;
    }
    Copy_CloseArchive(sPartitions[partition]);
    sPartitions[partition] = archive;
    sPartitionStatus = STATUS_DONE;
    return 0;
}

/* ADXF_LoadPartitionFromAfsNw: loads a partition from file a2 of partition a1.
 * The library keeps its table in a3. The port has its own, so it leaves a3 alone. */
int func_00322A68(int a0, int a1, int a2, void* a3) {
    GameFile file;
    return LoadPartition(a0, FindPartitionFile(a1, a2, &file) ? &file : NULL);
}

/* ADXF_LoadPartitionNw: loads a partition from the file named a1. */
int func_00322AF8(int a0, const char* a1, void* a2, void* a3) {
    GameFile file;
    if (!Copy_FindGameFile(a1, &file)) {
        SDL_LogError(SDL_LOG_CATEGORY_APPLICATION, "The game's folder doesn't have %s", a1 != NULL ? a1 : "(null)");
        return LoadPartition(a0, NULL);
    }
    return LoadPartition(a0, &file);
}

/* ADXF_StopPtLd: stops loading a partition, which is never still running here. */
void func_00322F58(void) {
}

/* ADXF_GetPtStat */
int func_00323000(int a0) {
    return a0 == sPartition ? sPartitionStatus : ERROR_PARAMETER;
}

/* ADXF_Open: opens a file in the game's folder. */
void* func_00323618(const char* a0, void* a1) {
    GameFile file;
    if (!Copy_FindGameFile(a0, &file)) {
        SDL_LogError(SDL_LOG_CATEGORY_APPLICATION, "The game's folder doesn't have %s", a0 != NULL ? a0 : "(null)");
        return NULL;
    }
    return OpenHandle(&file);
}

/* ADXF_OpenAfs: opens file idx of partition a0. */
void* func_00323918(int a0, int idx) {
    GameFile file;
    return FindPartitionFile(a0, idx, &file) ? OpenHandle(&file) : NULL;
}

void ADXF_Close(void* a0) {
    FileHandle* handle = a0;
    if (handle != NULL) {
        memset(handle, 0, sizeof(*handle));
    }
}

/* ADXF_ReadNw: reads up to a1 sectors into a2 and moves the position past them.
 * Returns how many. The rest of a file's last sector is zeros. */
int func_00323E80(void* a0, int a1, void* a2) {
    FileHandle* handle = a0;
    int count;
    if (handle == NULL || a1 < 0 || a2 == NULL) {
        return ERROR_PARAMETER;
    }
    count = handle->sectors - handle->position;
    if (count > a1) {
        count = a1;
    }
    if (count > 0 &&
        !Copy_ReadGameFile(&handle->file, (uint64_t)handle->position * SECTOR_SIZE, a2, (size_t)count * SECTOR_SIZE)) {
        handle->status = STATUS_ERROR;
        return count;
    }
    handle->position += count;
    handle->status = STATUS_DONE;
    return count;
}

/* ADXF_StopNw */
void func_00324008(void* heap) {
    FileHandle* handle = heap;
    if (handle != NULL) {
        handle->status = STATUS_STOPPED;
    }
}

/* ADXF_Seek: moves to sector a1, counted from the start (a2 is 0), the current
 * position (1) or the end (2). Returns the new position. */
int func_00324258(void* a0, int a1, int a2) {
    FileHandle* handle = a0;
    int64_t position = a1;
    if (handle == NULL || a2 < 0 || a2 > 2) {
        return ERROR_PARAMETER;
    }
    if (a2 == 1) {
        position += handle->position;
    } else if (a2 == 2) {
        position += handle->sectors;
    }
    if (position < 0) {
        position = 0;
    } else if (position > handle->sectors) {
        position = handle->sectors;
    }
    handle->position = (int)position;
    return handle->position;
}

/* ADXF_GetFsizeSct: the size in sectors. */
int func_003243C8(void* a0) {
    const FileHandle* handle = a0;
    return handle != NULL ? handle->sectors : 0;
}

/* ADXF_GetStat. The game doesn't check whether opening a file worked before it
 * waits for the read to finish, so no handle counts as finished. */
int func_003244C8(void* a0) {
    const FileHandle* handle = a0;
    return handle != NULL ? handle->status : STATUS_DONE;
}

void StmMgr_start(void) {
    STAND_IN(StmMgr_start);
}

void ADXT_Finish(void) {
    STAND_IN(ADXT_Finish);
}

void func_00325638(AdxmInitArg* arg) {
    STAND_IN(func_00325638, ARG(arg));
}

void ADXM_ShutdownThrd(void) {
    STAND_IN(ADXM_ShutdownThrd);
}

int Forward325C98_325DC0(void* a0) {
    STAND_IN(Forward325C98_325DC0, ARG(a0));
    return 0;
}

int Forward33F690_325DD8(int a0) {
    STAND_IN(Forward33F690_325DD8, ARG(a0));
    return 0;
}

void func_00326020(int v) {
    STAND_IN(func_00326020, ARG(v));
}

void Obj3260_Tramp_00336E88_D148(int a0, int a1) {
    STAND_IN(Obj3260_Tramp_00336E88_D148, ARG(a0), ARG(a1));
}

void Obj3260_Tramp_00337C00_D1F0(void) {
    STAND_IN(Obj3260_Tramp_00337C00_D1F0);
}

void Obj3260_Tramp_00337C88_D208(void) {
    STAND_IN(Obj3260_Tramp_00337C88_D208);
}

void func_003290B8(void* p) {
    STAND_IN(func_003290B8, ARG(p));
}

int ADXPS2_LoadFcacheDvd(void* p) {
    STAND_IN(ADXPS2_LoadFcacheDvd, ARG(p));
    return 0;
}

void Obj3290_SetGlobal_D003D1400(int a0) {
    STAND_IN(Obj3290_SetGlobal_D003D1400, ARG(a0));
}

void Obj3290_Tramp_003313F0_9278(int a0) {
    STAND_IN(Obj3290_Tramp_003313F0_9278, ARG(a0));
}

int Obj3290_Tramp_003313E0_9298(void) {
    STAND_IN(Obj3290_Tramp_003313E0_9298);
    return 0;
}

void ADX_InitHandlers(void* cfg) {
    STAND_IN(ADX_InitHandlers, ARG(cfg));
}

void ADXT_SetOutputMono(int a0) {
    STAND_IN(ADXT_SetOutputMono, ARG(a0));
}

void func_0032BAF0(const char* a0) {
    STAND_IN(func_0032BAF0, ARG(a0));
}

void ModuleStart_refCounted(void) {
    STAND_IN(ModuleStart_refCounted);
}

void AIXP_Finish(void) {
    STAND_IN(AIXP_Finish);
}

void* Forward3428A0_342870(void* a0, void* a1, int a2) {
    STAND_IN(Forward3428A0_342870, ARG(a0), ARG(a1), ARG(a2));
    return 0;
}

int Forward342910_342888(void* a0, int a1, int a2, int a3) {
    STAND_IN(Forward342910_342888, ARG(a0), ARG(a1), ARG(a2), ARG(a3));
    return 0;
}

int mwPlyCalcWorkCprmSfd(void* p) {
    STAND_IN(mwPlyCalcWorkCprmSfd, ARG(p));
    return 0;
}

void* func_00343E28(void* cp) {
    STAND_IN(func_00343E28, ARG(cp));
    return 0;
}

int Forward3443E0_3443C8(void* a0, int a1, int a2, int a3) {
    STAND_IN(Forward3443E0_3443C8, ARG(a0), ARG(a1), ARG(a2), ARG(a3));
    return 0;
}

void mwPlySetMallocFn(void* fn1, void* fn2, void* obj) {
    STAND_IN(mwPlySetMallocFn, ARG(fn1), ARG(fn2), ARG(obj));
}

int func_003447A8(void* m, void* size, void* inf) {
    STAND_IN(func_003447A8, ARG(m), ARG(size), ARG(inf));
    return 0;
}

int mwPlyRelFrm(void* a0, int a1) {
    STAND_IN(mwPlyRelFrm, ARG(a0), ARG(a1));
    return 0;
}

void func_003452D8(void* prm) {
    STAND_IN(func_003452D8, ARG(prm));
}

void mwPlyFinishSfdFx(void) {
    STAND_IN(mwPlyFinishSfdFx);
}

int func_00345B88(void* a0) {
    STAND_IN(func_00345B88, ARG(a0));
    return 0;
}

int Forward345EE0_345EC8(void* a0, int a1, int a2, int a3) {
    STAND_IN(Forward345EE0_345EC8, ARG(a0), ARG(a1), ARG(a2), ARG(a3));
    return 0;
}

void func_00345F48(void* mw, int sw) {
    STAND_IN(func_00345F48, ARG(mw), ARG(sw));
}

void mwPlyStartAfs(void* a0, int a1, int a2) {
    STAND_IN(mwPlyStartAfs, ARG(a0), ARG(a1), ARG(a2));
}

int Forward325F20_3466A8(void* a0, int a1, int a2, int a3) {
    STAND_IN(Forward325F20_3466A8, ARG(a0), ARG(a1), ARG(a2), ARG(a3));
    return 0;
}

int mwPlyGetStat(MwsfHn* mw) {
    STAND_IN(mwPlyGetStat, ARG(mw));
    return 0;
}

void mwPlySetOutVol(void* a0, int a1) {
    STAND_IN(mwPlySetOutVol, ARG(a0), ARG(a1));
}

void mwPlySetTimerCh(int condition) {
    STAND_IN(mwPlySetTimerCh, ARG(condition));
}

int Forward347218_3471F0(void* a0, int a1, int a2) {
    STAND_IN(Forward347218_3471F0, ARG(a0), ARG(a1), ARG(a2));
    return 0;
}

int mwPlyFxSetLumiPrm(void* h, int a, int b, int c) {
    STAND_IN(mwPlyFxSetLumiPrm, ARG(h), ARG(a), ARG(b), ARG(c));
    return 0;
}

void mwPlyStartAfsLp(MwsfHn* mw, int a1, int a2) {
    STAND_IN(mwPlyStartAfsLp, ARG(mw), ARG(a1), ARG(a2));
}

int func_003481D8(void) {
    STAND_IN(func_003481D8);
    return 0;
}

void func_003498E8(void* h, void* a1, void* a2) {
    STAND_IN(func_003498E8, ARG(h), ARG(a1), ARG(a2));
}

int Forward349988_349960(void* a0, void* a1, void* a2, int a3) {
    STAND_IN(Forward349988_349960, ARG(a0), ARG(a1), ARG(a2), ARG(a3));
    return 0;
}
