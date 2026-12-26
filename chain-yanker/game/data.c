#include "game/data.h"

#include "bindings/system.h"
#include "copy/files.h"
#include "ps2/libc.h"

/* More startup objects than this can't be right. */
enum { MAX_OBJECTS = LOADED_FILE_COUNT, LAST_OBJECT = 0xFFFF };

/* Copies a table to its own address, where the game's code looks for it. */
static int Read(unsigned int address, unsigned int size) {
    return Copy_ReadProgramData(address, (void*)address, size);
}

static int ReadText(unsigned int address) {
    const char* text = (const char*)address;
    unsigned int i;
    for (i = 0; i < GAME_TEXT_SIZE; i++) {
        if (!Read(address + i, 1)) {
            return 0;
        }
        if (text[i] == '\0') {
            return i > 0;
        }
    }
    return 0;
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

static int ReadFormat(unsigned int address, int numbers) {
    return ReadText(address) && TakesNumbers((const char*)address, numbers);
}

/* Reads a format that takes a text, then this many numbers, and nothing else. */
static int ReadNameFormat(unsigned int address, int numbers) {
    const char* format = (const char*)address;
    if (!ReadText(address)) {
        return 0;
    }
    format += strcspn(format, "%");
    return format[0] == '%' && format[1] == 's' && TakesNumbers(format + 2, numbers);
}

/* Reads a table of addresses of texts, and the texts from this one on. */
static int ReadTexts(unsigned int address, int first, int count) {
    const unsigned int* texts = (const unsigned int*)address;
    int i;
    if (!Read(address, (unsigned int)count * 4)) {
        return 0;
    }
    for (i = first; i < count; i++) {
        if (!ReadText(texts[i])) {
            return 0;
        }
    }
    return 1;
}

static int ReadObjects(void) {
    const int* object;
    int i;
    if (!Read(0x003C3CC4, 4)) {
        return 0;
    }
    for (i = 0; i <= MAX_OBJECTS; i++) {
        object = D_003C3CC4 + i * 2;
        if (!Read((unsigned int)object, 4)) {
            return 0;
        }
        if (object[0] == LAST_OBJECT) {
            return 1;
        }
        if (!Read((unsigned int)&object[1], 4) || object[0] < 0 || object[0] >> 8 >= OBJECT_KIND_COUNT ||
            object[1] < 0 || object[1] >= LOADED_FILE_COUNT) {
            return 0;
        }
    }
    return 0;
}

static int ReadAll(void) {
    /* Tables, by their address and size */
    static const unsigned int tables[][2] = {
        {0x003BD880, 16},                    /* cIDBase_clear: a vector */
        {0x003C1180, 16},                    /* the size of the screen */
        {0x003C11AC, 8},                     /* where effects and layouts have their textures in video memory */
        {0x003C2380, 12},                    /* the font, and the managers of layouts */
        {0x003C23A4, 4},                     /* the messages */
        {0x003C2558, 4},                     /* the modules */
        {0x003C2648, 4},                     /* the memory card's screens */
        {0x003C2F84, 4},                     /* the scenario */
        {0x003C3B60, 32},                    /* the debug text's colours */
        {0x003C3C18, 16},                    /* FileNameFromObjId: the digits */
        {0x003C3CC8, 12},                    /* func_0030B870: the picture that's shown, and its layers */
        {0x003C3D08, 4},                     /* func_0030F348, a Mersenne Twister: where it is in its numbers, */
        {0x003C3D10, 8},                     /* and the two values it combines them with */
        {0x003C3D50, 2 * 4 * PAD_BIT_COUNT}, /* PadRec_update: the buttons for each bit, for Japanese and the others */
        {0x003F2060, 256},                   /* func_00373FF0: a volume in tenths of a decibel for each from 0 to 127 */
        {0x003F8560, 8},                     /* the graphics library's mode */
        {0x0041EE70, 20},                    /* func_0015E0A0: the graphics chip's number for each type of image */
        {0x0041EE88, 20},                    /* func_0015E2E0: the same for another type of image */
        {0x0044AF78, 1},                     /* cIDManager_getLocalFileName: the path before it's formatted */
        {0x0044D070, 1},                     /* cBgmData_Reset: the name before there is one */
        {0x0044D1C8, 32},                    /* cTaskManager's virtual functions */
        {0x0044E050, 64},                    /* ESLib_ESCatMullRom: a matrix */
        {0x0045F039, 256},                   /* the C library: what each character is */
    };
    int i;
    for (i = 0; i < (int)(sizeof(tables) / sizeof(tables[0])); i++) {
        if (!Read(tables[i][0], tables[i][1])) {
            return 0;
        }
    }
    return
        /* func_0030D358 and func_0030D5C8: the files that the startup loads, and what they're called inside a pack */
        ReadTexts(0x003C3BC8, 1, STARTUP_FILE_COUNT) && ReadText(0x00450540) &&
        /* FileNameFromObjId: the folder for each kind of object, and the objects that func_0030D5C8 loads */
        ReadTexts(0x003C3BF8, 0, OBJECT_KIND_COUNT) && ReadObjects() &&
        /* FileBuf_init: the debug fonts */
        ReadText(0x0044E030) && ReadText(0x0044E040) &&
        /* func_001FF858: the other name of every folder, the archive, and its list. func_001FFA68: what's between
         * folders */
        ReadText(0x0042C6B0) && ReadText(0x0042C6B8) && ReadText(0x0042C6C8) && ReadText(0x0042C750) &&
        /* func_00150AA8: the lines it prints */
        ReadFormat(0x0041ECC0, 2) && ReadFormat(0x0041ECD8, 4) && ReadFormat(0x0041ED08, 2) &&
        ReadFormat(0x0041ED28, 2) && ReadFormat(0x0041ED48, 2) &&
        /* cIDManager_setIDData: what's in a layout's pack. cIDManager_getLocalFileName: its path, for each language */
        ReadText(0x0044AF70) && ReadNameFormat(0x0044AF80, 0) && ReadNameFormat(0x0044AF90, 0) &&
        ReadNameFormat(0x0044AFA8, 0) && ReadNameFormat(0x0044AFC0, 0) && ReadNameFormat(0x0044AFD8, 0) &&
        ReadNameFormat(0x0044AFF0, 0) && ReadNameFormat(0x0044B008, 0) &&
        /* The banks of effects: two names, the path, what a file starts with, and the names that have a number */
        ReadText(0x0044CE28) && ReadText(0x0044CE30) && ReadNameFormat(0x0044CF68, 0) && ReadText(0x0044CFB8) &&
        ReadTexts(0x003C3100, 0, BANK_KIND_COUNT) && ReadNameFormat(0x0044D010, 1) && ReadNameFormat(0x0044D018, 1) &&
        /* func_002CA220: what CRI's library makes the key to the music from */
        ReadText(0x0044CE20) &&
        /* cBgmData: the paths of the tables of music and of the archives with it */
        ReadFormat(0x0044D078, 1) && ReadFormat(0x0044D088, 1) && ReadFormat(0x0044D0B0, 1) &&
        ReadFormat(0x0044D0C0, 1) && ReadNameFormat(0x0044D0D8, 0) &&
        /* func_002B5028: the paths of the movies. func_002D3750: what it prints about one. func_002D3D88: what an image
         * starts with */
        ReadText(0x0044B290) && ReadText(0x0044B2A8) && ReadText(0x0044B2B8) && ReadText(0x0044B2D0) &&
        ReadText(0x0044B2E0) && ReadText(0x0044B2F0) && ReadFormat(0x0044D160, 0) && ReadFormat(0x0044D170, 0) &&
        ReadFormat(0x0044D178, 0) && ReadText(0x0044D188);
}

int Game_LoadData(void) {
    if (!ReadAll()) {
        Ps2_LogError("The game's program doesn't have its data where the port expects it. The port needs the NTSC-U "
                     "version, SLUS-21503");
        return 0;
    }
    return 1;
}
