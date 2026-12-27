#include "game/data.h"

#include "bindings/system.h"
#include "copy/files.h"
#include "game/outside.h"
#include "game/room.h"
#include "game/player.h"
#include "game/scenery.h"
#include "ps2/libc.h"

extern cVtEnt D_0041DBB0[]; /* the methods of the player's camera */
void func_00139090(char* self);

/* The sections of the program that hold data: .data, .sndata and .rodata. Its code comes before
 * them. The room for the variables that start as zeros, .sbss and .bss, comes after them. */
enum { DATA_START = 0x003BBF80, DATA_END = 0x00460BA0, ZEROS_START = 0x00460D00, ZEROS_END = 0x007867B4 };

/* More startup objects than this can't be right. */
enum { MAX_OBJECTS = LOADED_FILE_COUNT, LAST_OBJECT = 0xFFFF };

/* Whether this much of the data is at an address. */
static int HasData(const void* data, unsigned int size) {
    const unsigned int address = (unsigned int)data;
    return address >= DATA_START && address <= DATA_END && size <= DATA_END - address;
}

static int IsText(const char* text) {
    int i;
    for (i = 0; i < GAME_TEXT_SIZE && HasData(text + i, 1); i++) {
        if (text[i] == '\0') {
            return i > 0;
        }
    }
    return 0;
}

static int AreTexts(char* const* texts, int count) {
    int i;
    for (i = 0; i < count; i++) {
        if (!IsText(texts[i])) {
            return 0;
        }
    }
    return 1;
}

/* Whether a format for printf takes this many numbers and nothing else. */
static int TakesNumbers(const char* format, int numbers) {
    while (*(format += strcspn(format, "%")) != '\0') {
        format += 1 + strspn(format + 1, "0123456789-+ #");
        if (strspn(format, "diuxX") == 0) {
            return 0;
        }
        numbers--;
    }
    return numbers == 0;
}

static int IsFormat(const char* format, int numbers) {
    return IsText(format) && TakesNumbers(format, numbers);
}

/* Whether a format takes a text, then this many numbers, and nothing else. */
static int IsNameFormat(const char* format, int numbers) {
    if (!IsText(format)) {
        return 0;
    }
    format += strcspn(format, "%");
    return format[0] == '%' && format[1] == 's' && TakesNumbers(format + 2, numbers);
}

static int AreObjects(const int* object) {
    int i;
    for (i = 0; i <= MAX_OBJECTS && HasData(object, 4); i++, object += 2) {
        if (object[0] == LAST_OBJECT) {
            return 1;
        }
        if (!HasData(object, 8) || object[0] < 0 || object[0] >> 8 >= OBJECT_KIND_COUNT || object[1] < 0 ||
            object[1] >= LOADED_FILE_COUNT) {
            return 0;
        }
    }
    return 0;
}

/* Whether it's a table of rooms that has the title screen's. */
static int AreRooms(const RoomRecord* record) {
    int i, hasTitle = 0;
    for (i = 0; i < ROOM_COUNT && record[i].room != NO_ROOM; i++) {
        hasTitle = hasTitle || record[i].room == ROOM_TITLE;
    }
    return i < ROOM_COUNT && hasTitle;
}

/* Whether the methods of scenery are the ones that the port has. */
static int AreSceneryMethods(void) {
    return D_00450CE8[SCENERY_MOVE].pfn == (void*)func_00318B58 &&
           D_00450CE8[SCENERY_DRAW].pfn == (void*)cModel_Trans &&
           D_00450CE8[SCENERY_QUEUE].pfn == (void*)cModel_Tag_set_scr &&
           D_00450CE8[SCENERY_IS_HIDDEN].pfn == (void*)func_00319848 &&
           D_00450CE8[SCENERY_START].pfn == (void*)objScroll_init;
}

/* Whether the player has the methods that the port has. */
static int ArePlayerMethods(void) {
    const cVtEnt* methods = (const cVtEnt*)D_0041D220;
    return methods[PLAYER_START].pfn == (void*)func_00107F58 && methods[PLAYER_MOVE].pfn == (void*)func_00108AB0 &&
           methods[SCENERY_DRAW].pfn == (void*)cModel_Trans && methods[MODEL_QUEUE].pfn == (void*)cModel_Tag_set_rate;
}

/* Whether a table of the names of the player's meshes is where it should be. */
static int ArePlayerNames(void) {
    const char* const names[] = {D_0041B808, D_0041B810, D_0041B818, D_0041B820, D_0041B828, D_0041B830, D_0041B838,
                                 D_0041B840, D_0041B848, D_0041B850, D_0041B858, D_0041B860, D_0041B868, D_0041B870,
                                 D_0041B878, D_0041B880, D_0041B888, D_0041B890, D_0041B898};
    unsigned int i;
    for (i = 0; i < sizeof(names) / sizeof(names[0]); i++) {
        if (!IsText(names[i])) {
            return 0;
        }
    }
    return 1;
}

/* Whether the player's camera has the methods that the port has or stands in for. */
static int AreCameraMethods(void) {
    enum { RESET = 1, MOVE = 2 };
    return D_0041DBB0[RESET].pfn == (void*)func_00139090 && D_0041DBB0[MOVE].pfn == (void*)cCamera_stepState;
}

/* Whether the names, formats and objects that the game's code uses are where they should be. */
static int IsExpected(void) {
    return
        /* func_0030D358 and func_0030D5C8: the files that the startup loads, and what they're called inside a pack */
        AreTexts(D_003C3BC8 + 1, STARTUP_FILE_COUNT - 1) && IsText(D_00450540) && IsText(D_0044AD58) &&
        /* FileNameFromObjId: the folder for each kind of object. func_0030D5C8: the objects it loads */
        AreTexts(D_003C3BF8, OBJECT_KIND_COUNT) && AreObjects(D_003C3CC4) &&
        /* The rooms, the path of a room's file, and what the sizes of its lists are called in it */
        AreRooms(D_003C26C0) && IsFormat(D_00450EC0, 3) && IsText(D_0044AD60) && IsText(D_0044AD68) &&
        IsText(D_0044AD70) &&
        /* The scenery and the light in a room's file, and the camera */
        IsText(D_00450EF0) && IsText(D_00450EF8) && IsText(D_00450F00) && IsText(D_00450F08) && AreSceneryMethods() &&
        IsText(D_0044D248) && IsText(D_0044D258) && IsText(D_0044D260) && IsText(D_0044D268) && AreCameraMethods() &&
        /* The player */
        ArePlayerMethods() && ArePlayerNames() &&
        /* MoveObj: the line it prints */
        IsFormat(D_00450AF8, 1) &&
        /* FileBuf_init: the two debug fonts */
        IsText(D_0044E030) && IsText(D_0044E040) &&
        /* func_001FF858: the other name of every folder, the archive, and its list. func_001FFA68: what separates the
         * folders in a path */
        IsText(D_0042C6B0) && IsText(D_0042C6B8) && IsText(D_0042C6C8) && IsText(D_0042C750) &&
        /* func_00150AA8: the lines it prints */
        IsFormat(D_0041ECC0, 2) && IsFormat(D_0041ECD8, 4) && IsFormat(D_0041ED08, 2) && IsFormat(D_0041ED28, 2) &&
        IsFormat(D_0041ED48, 2) &&
        /* cIDManager_setIDData: what's in a layout's pack. cIDManager_getLocalFileName: its path, for each language */
        IsText(D_0044AF70) && IsNameFormat(D_0044AF80, 0) && IsNameFormat(D_0044AF90, 0) &&
        IsNameFormat(D_0044AFA8, 0) && IsNameFormat(D_0044AFC0, 0) && IsNameFormat(D_0044AFD8, 0) &&
        IsNameFormat(D_0044AFF0, 0) && IsNameFormat(D_0044B008, 0) &&
        /* The banks of effects: two names, the path, what a file starts with, and the names that have a number */
        IsText(D_0044CE28) && IsText(D_0044CE30) && IsNameFormat(D_0044CF68, 0) && IsText(D_0044CFB8) &&
        AreTexts(D_003C3100, BANK_KIND_COUNT) && IsNameFormat(D_0044D010, 1) && IsNameFormat(D_0044D018, 1) &&
        /* func_002CA220: what CRI's library makes the key to the music from */
        IsText(D_0044CE20) &&
        /* cBgmData_LoadNumbered: the paths of the tables of music. cBgmData_PrepareDecode: those of the archives */
        IsFormat(D_0044D078, 1) && IsFormat(D_0044D088, 1) && IsFormat(D_0044D0B0, 1) && IsFormat(D_0044D0C0, 1) &&
        IsNameFormat(D_0044D0D8, 0) &&
        /* func_002B5028: the paths of the movies. func_002D3750: what it prints about one. func_002D3D88: what an image
         * starts with */
        IsText(D_0044B290) && IsText(D_0044B2A8) && IsText(D_0044B2B8) && IsText(D_0044B2D0) && IsText(D_0044B2E0) &&
        IsText(D_0044B2F0) && IsFormat(D_0044D160, 0) && IsFormat(D_0044D170, 0) && IsFormat(D_0044D178, 0) &&
        IsText(D_0044D188);
}

int Game_LoadData(void) {
    if (!Copy_ReadProgramData(DATA_START, (void*)DATA_START, DATA_END - DATA_START) || !IsExpected()) {
        Ps2_LogError("The game's program doesn't have its data where the port expects it. The port needs the NTSC-U "
                     "version, SLUS-21503");
        return 0;
    }
    memset((void*)ZEROS_START, 0, ZEROS_END - ZEROS_START);
    return 1;
}
