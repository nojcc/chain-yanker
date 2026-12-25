/* The memory card library, on the cards of ps2host/memory_card.h. A request is done at
 * once, but its result waits for sceMcSync, and no other request is taken until then. */
#include "bindings/memcard.h"

#include "ps2host/memory_card.h"

using namespace Ps2Host;

/* Why a request isn't taken. */
enum { NOT_STARTED = -100, BUSY = -200, NO_NAME = -210 };

/* What sceMcSync calls the requests. */
enum {
    GET_INFO = 1,
    OPEN = 2,
    CLOSE = 3,
    SEEK = 4,
    READ = 5,
    MKDIR = 11,
    CHDIR = 12,
    GET_DIR = 13,
    DELETE = 15,
    FORMAT = 16,
    UNFORMAT = 17,
    GET_ENT_SPACE = 18,
    RENAME = 19,
    WRITE_FAST = 27,
};

static struct {
    int started;
    int request; /* the one whose result wasn't fetched yet, or 0 */
    int result;
    int listed; /* how many entries sceMcGetDir gave of the same list */
} sLibrary;

/* Returns 0 if a request can be taken. */
static int Refuse(void) {
    return !sLibrary.started ? NOT_STARTED : sLibrary.request != 0 ? BUSY : 0;
}

static int Refuse(const char* name) {
    const int refusal = Refuse();
    return refusal == 0 && (name == nullptr || *name == '\0') ? NO_NAME : refusal;
}

static int Finish(int request, int result) {
    sLibrary.request = request;
    sLibrary.result = result;
    return 0;
}

/* Slots other than the first are those of a Multitap, which isn't there. */
static int GetCard(int port, int slot) {
    return slot == 0 ? port : -1;
}

int sceMcInit(void) {
    sLibrary = {};
    sLibrary.started = 1;
    return 0;
}

int sceMcEnd(void) {
    sLibrary = {};
    return 1;
}

/* Nothing is ever still running, so both modes, waiting and asking, do the same. */
int sceMcSync(int mode, int* cmd, int* result) {
    if (sLibrary.request == 0) {
        return -1;
    }
    if (cmd != nullptr) {
        *cmd = sLibrary.request;
    }
    if (result != nullptr) {
        *result = sLibrary.result;
    }
    sLibrary.request = 0;
    return 1;
}

int sceMcGetInfo(int port, int slot, int* type, int* free, int* format) {
    if (const int refusal = Refuse()) {
        return refusal;
    }
    const int card = GetCard(port, slot);
    const int result = CheckMemoryCard(card);
    const bool isUsable = result == 0 || result == kMemoryCardChanged;
    if (type != nullptr) {
        *type = result == kNoMemoryCard ? 0 : 2; /* a PS2 card */
    }
    if (free != nullptr) {
        *free = isUsable ? GetMemoryCardSpace(card) : 0;
    }
    if (format != nullptr) {
        *format = isUsable;
    }
    return Finish(GET_INFO, result);
}

int sceMcOpen(int port, int slot, const char* name, int mode) {
    const int refusal = Refuse(name);
    return refusal != 0 ? refusal : Finish(OPEN, OpenMemoryCardFile(GetCard(port, slot), name, mode));
}

int sceMcClose(int fd) {
    const int refusal = Refuse();
    return refusal != 0 ? refusal : Finish(CLOSE, CloseMemoryCardFile(fd));
}

int sceMcSeek(int fd, int offset, int mode) {
    const int refusal = Refuse();
    return refusal != 0 ? refusal : Finish(SEEK, SeekMemoryCardFile(fd, offset, mode));
}

int sceMcRead(int fd, void* buf, int size) {
    const int refusal = Refuse();
    return refusal != 0 ? refusal : Finish(READ, ReadMemoryCardFile(fd, buf, size));
}

int sceMcWriteFast(int fd, const void* buf, int size) {
    const int refusal = Refuse();
    return refusal != 0 ? refusal : Finish(WRITE_FAST, WriteMemoryCardFile(fd, buf, size));
}

int sceMcMkdir(int port, int slot, const char* name) {
    const int refusal = Refuse(name);
    return refusal != 0 ? refusal : Finish(MKDIR, MakeMemoryCardFolder(GetCard(port, slot), name));
}

int sceMcChdir(int port, int slot, const char* name, char* pwd) {
    const int refusal = Refuse(name);
    return refusal != 0 ? refusal : Finish(CHDIR, ChangeMemoryCardFolder(GetCard(port, slot), name, pwd));
}

/* Mode 0 starts a list, and any other goes on with it. */
int sceMcGetDir(int port, int slot, const char* name, unsigned int mode, int maxent, void* table) {
    if (const int refusal = Refuse(name)) {
        return refusal;
    }
    if (mode == 0) {
        sLibrary.listed = 0;
    }
    const int found =
        ListMemoryCard(GetCard(port, slot), name, sLibrary.listed, static_cast<MemoryCardEntry*>(table), maxent);
    if (found > 0 && maxent > 0) {
        sLibrary.listed += found;
    }
    return Finish(GET_DIR, found);
}

int sceMcDelete(int port, int slot, const char* name) {
    const int refusal = Refuse(name);
    return refusal != 0 ? refusal : Finish(DELETE, DeleteFromMemoryCard(GetCard(port, slot), name));
}

int sceMcRename(int port, int slot, const char* from, const char* to) {
    const int refusal = to == nullptr && Refuse() == 0 ? NO_NAME : Refuse(from);
    return refusal != 0 ? refusal : Finish(RENAME, RenameOnMemoryCard(GetCard(port, slot), from, to));
}

int sceMcGetEntSpace(int port, int slot, const char* path) {
    const int refusal = Refuse(path);
    return refusal != 0 ? refusal : Finish(GET_ENT_SPACE, CountFreeMemoryCardEntries(GetCard(port, slot), path));
}

int sceMcFormat(int port, int slot) {
    const int refusal = Refuse();
    return refusal != 0 ? refusal : Finish(FORMAT, FormatMemoryCard(GetCard(port, slot)));
}

int sceMcUnformat(int port, int slot) {
    const int refusal = Refuse();
    return refusal != 0 ? refusal : Finish(UNFORMAT, UnformatMemoryCard(GetCard(port, slot)));
}
