/* Corrects the size of a task in the decompilation's godhand/cTaskManager.h, and
 * keeps the rest of it. A task holds pointers, so it's larger here. */
#ifndef PS2_REPLACEMENTS_CTASKMANAGER_H
#define PS2_REPLACEMENTS_CTASKMANAGER_H

#include "godhand/cTaskWork.h"

#include_next "godhand/cTaskManager.h"

#undef TASKMGR_WORK_SIZE
#define TASKMGR_WORK_SIZE ((int)sizeof(cTaskWork))

#endif
