#include "game/data.h"

#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include <SDL3/SDL_log.h>

#include "copy/files.h"

/* More startup objects than this can't be right. */
enum { MAX_OBJECTS = LOADED_FILE_COUNT, LAST_OBJECT = 0xFFFF };

char* D_003C3BC8[STARTUP_FILE_COUNT];
char D_0044E030[GAME_TEXT_SIZE], D_0044E040[GAME_TEXT_SIZE];
char* D_003C3BF8[OBJECT_KIND_COUNT];
char D_003C3C18[DIGIT_COUNT];
int* D_003C3CC4;
char D_00450540[GAME_TEXT_SIZE];
char D_0042C6B0[GAME_TEXT_SIZE], D_0042C6B8[GAME_TEXT_SIZE], D_0042C6C8[GAME_TEXT_SIZE];
char D_0042C750[GAME_TEXT_SIZE];
int D_003C3D08;
unsigned int D_003C3D10[2];
unsigned int D_003C3D50[PAD_BIT_COUNT], D_003C3E50[PAD_BIT_COUNT];

unsigned int D_003C3B60[TEXT_COLOR_COUNT];
unsigned char D_003C3CC8[2];
int D_003C3CD0;
char D_0041ECC0[GAME_TEXT_SIZE], D_0041ECD8[GAME_TEXT_SIZE], D_0041ED08[GAME_TEXT_SIZE], D_0041ED28[GAME_TEXT_SIZE],
    D_0041ED48[GAME_TEXT_SIZE];
int D_0041EE70[IMAGE_TYPE_COUNT], D_0041EE88[IMAGE_TYPE_COUNT];

float D_003BD880[4];
float D_0044E050[16];
int D_003C11B0;
char D_0044AF70[GAME_TEXT_SIZE];
char D_0044AF78;
char D_0044AF80[GAME_TEXT_SIZE], D_0044AF90[GAME_TEXT_SIZE], D_0044AFA8[GAME_TEXT_SIZE], D_0044AFC0[GAME_TEXT_SIZE],
    D_0044AFD8[GAME_TEXT_SIZE], D_0044AFF0[GAME_TEXT_SIZE], D_0044B008[GAME_TEXT_SIZE];

char D_0044CE20[GAME_TEXT_SIZE];
char D_0044CE28[GAME_TEXT_SIZE], D_0044CE30[GAME_TEXT_SIZE], D_0044CF68[GAME_TEXT_SIZE], D_0044CFB8[GAME_TEXT_SIZE];
char D_0044D010[GAME_TEXT_SIZE], D_0044D018[GAME_TEXT_SIZE];
static char sBankKinds[BANK_KIND_COUNT][GAME_TEXT_SIZE];
char* D_003C3100[BANK_KIND_COUNT];
char D_0044D078[GAME_TEXT_SIZE], D_0044D088[GAME_TEXT_SIZE], D_0044D0B0[GAME_TEXT_SIZE], D_0044D0C0[GAME_TEXT_SIZE],
    D_0044D0D8[GAME_TEXT_SIZE];
char D_0044D070;
short D_003F2060[VOLUME_COUNT];
char D_0044B290[GAME_TEXT_SIZE], D_0044B2A8[GAME_TEXT_SIZE], D_0044B2B8[GAME_TEXT_SIZE], D_0044B2D0[GAME_TEXT_SIZE],
    D_0044B2E0[GAME_TEXT_SIZE], D_0044B2F0[GAME_TEXT_SIZE];
char D_0044D160[GAME_TEXT_SIZE], D_0044D170[GAME_TEXT_SIZE], D_0044D178[GAME_TEXT_SIZE], D_0044D188[GAME_TEXT_SIZE];

static char sStartupFiles[STARTUP_FILE_COUNT][GAME_TEXT_SIZE];
static char sFolders[OBJECT_KIND_COUNT][GAME_TEXT_SIZE];
static int sObjects[MAX_OBJECTS + 1][2];

static int ReadBytes(uint32_t address, void* to, uint32_t size) {
    const void* data = Copy_GetProgramData(address, size);
    if (data == NULL) {
        return 0;
    }
    memcpy(to, data, size);
    return 1;
}

/* The program and every system the port runs on are little-endian. */
static int ReadWords(uint32_t address, void* to, uint32_t count) {
    return ReadBytes(address, to, count * 4);
}

static int ReadText(uint32_t address, char* to) {
    uint32_t i;
    for (i = 0; i < GAME_TEXT_SIZE; i++) {
        if (!ReadBytes(address + i, &to[i], 1)) {
            return 0;
        }
        if (to[i] == '\0') {
            return i > 0;
        }
    }
    return 0;
}

/* Whether a format for printf takes this many numbers and nothing else. */
static int TakesNumbers(const char* format, int numbers) {
    while ((format = strchr(format, '%')) != NULL) {
        format += 1 + strspn(format + 1, "0123456789-+ #");
        if (*format == '\0' || strchr("diuxX", *format) == NULL) {
            return 0;
        }
        numbers--;
    }
    return numbers == 0;
}

static int ReadFormat(uint32_t address, char* to, int numbers) {
    return ReadText(address, to) && TakesNumbers(to, numbers);
}

/* Reads a format that takes a text and nothing else. */
static int ReadPathFormat(uint32_t address, char* to) {
    const char* at;
    return ReadText(address, to) && (at = strchr(to, '%')) != NULL && at[1] == 's' && strchr(at + 1, '%') == NULL;
}

/* Reads a format that takes a text and then a number, and nothing else. */
static int ReadNameFormat(uint32_t address, char* to) {
    const char* at;
    return ReadText(address, to) && (at = strchr(to, '%')) != NULL && at[1] == 's' && TakesNumbers(at + 2, 1);
}

/* Reads a table of addresses of texts. An address of 0 gives NULL. */
static int ReadTexts(uint32_t address, char** to, char (*texts)[GAME_TEXT_SIZE], uint32_t count) {
    uint32_t i;
    for (i = 0; i < count; i++) {
        uint32_t text;
        if (!ReadWords(address + i * 4, &text, 1) || (text != 0 && !ReadText(text, texts[i]))) {
            return 0;
        }
        to[i] = text != 0 ? texts[i] : NULL;
    }
    return 1;
}

static int ReadObjects(uint32_t address) {
    uint32_t objects;
    int i;
    if (!ReadWords(address, &objects, 1)) {
        return 0;
    }
    for (i = 0; i <= MAX_OBJECTS; i++) {
        if (!ReadWords(objects + (uint32_t)i * 8, sObjects[i], 1)) {
            return 0;
        }
        if (sObjects[i][0] == LAST_OBJECT) {
            D_003C3CC4 = sObjects[0];
            return 1;
        }
        if (!ReadWords(objects + (uint32_t)i * 8 + 4, &sObjects[i][1], 1) || sObjects[i][0] < 0 ||
            sObjects[i][0] >> 8 >= OBJECT_KIND_COUNT || sObjects[i][1] < 0 || sObjects[i][1] >= LOADED_FILE_COUNT) {
            return 0;
        }
    }
    return 0;
}

static int HasAll(char* const* texts, int first, int count) {
    int i;
    for (i = first; i < count; i++) {
        if (texts[i] == NULL) {
            return 0;
        }
    }
    return 1;
}

int Game_LoadData(void) {
    if (ReadTexts(0x003C3BC8, D_003C3BC8, sStartupFiles, STARTUP_FILE_COUNT) &&
        HasAll(D_003C3BC8, 1, STARTUP_FILE_COUNT) && ReadText(0x0044E030, D_0044E030) &&
        ReadText(0x0044E040, D_0044E040) && ReadTexts(0x003C3BF8, D_003C3BF8, sFolders, OBJECT_KIND_COUNT) &&
        HasAll(D_003C3BF8, 0, OBJECT_KIND_COUNT) && ReadBytes(0x003C3C18, D_003C3C18, DIGIT_COUNT) &&
        ReadObjects(0x003C3CC4) && ReadText(0x00450540, D_00450540) && ReadText(0x0042C6B0, D_0042C6B0) &&
        ReadText(0x0042C6B8, D_0042C6B8) && ReadText(0x0042C6C8, D_0042C6C8) && ReadText(0x0042C750, D_0042C750) &&
        ReadWords(0x003C3D08, &D_003C3D08, 1) && ReadWords(0x003C3D10, D_003C3D10, 2) &&
        ReadWords(0x003C3D50, D_003C3D50, PAD_BIT_COUNT) && ReadWords(0x003C3E50, D_003C3E50, PAD_BIT_COUNT) &&
        ReadBytes(0x003C3CC8, D_003C3CC8, 2) && ReadWords(0x003C3CD0, &D_003C3CD0, 1) &&
        ReadWords(0x003C3B60, D_003C3B60, TEXT_COLOR_COUNT) && ReadFormat(0x0041ECC0, D_0041ECC0, 2) &&
        ReadFormat(0x0041ECD8, D_0041ECD8, 4) && ReadFormat(0x0041ED08, D_0041ED08, 2) &&
        ReadFormat(0x0041ED28, D_0041ED28, 2) && ReadFormat(0x0041ED48, D_0041ED48, 2) &&
        ReadWords(0x0041EE70, D_0041EE70, IMAGE_TYPE_COUNT) && ReadWords(0x0041EE88, D_0041EE88, IMAGE_TYPE_COUNT) &&
        ReadWords(0x003BD880, D_003BD880, 4) && ReadWords(0x0044E050, D_0044E050, 16) &&
        ReadWords(0x003C11B0, &D_003C11B0, 1) && ReadText(0x0044AF70, D_0044AF70) &&
        ReadBytes(0x0044AF78, &D_0044AF78, 1) && ReadPathFormat(0x0044AF80, D_0044AF80) &&
        ReadPathFormat(0x0044AF90, D_0044AF90) && ReadPathFormat(0x0044AFA8, D_0044AFA8) &&
        ReadPathFormat(0x0044AFC0, D_0044AFC0) && ReadPathFormat(0x0044AFD8, D_0044AFD8) &&
        ReadPathFormat(0x0044AFF0, D_0044AFF0) && ReadPathFormat(0x0044B008, D_0044B008) &&
        ReadText(0x0044CE28, D_0044CE28) && ReadText(0x0044CE30, D_0044CE30) &&
        ReadPathFormat(0x0044CF68, D_0044CF68) && ReadText(0x0044CFB8, D_0044CFB8) &&
        ReadNameFormat(0x0044D010, D_0044D010) && ReadNameFormat(0x0044D018, D_0044D018) &&
        ReadTexts(0x003C3100, D_003C3100, sBankKinds, BANK_KIND_COUNT) && HasAll(D_003C3100, 0, BANK_KIND_COUNT) &&
        ReadText(0x0044CE20, D_0044CE20) && ReadFormat(0x0044D078, D_0044D078, 1) &&
        ReadFormat(0x0044D088, D_0044D088, 1) && ReadFormat(0x0044D0B0, D_0044D0B0, 1) &&
        ReadFormat(0x0044D0C0, D_0044D0C0, 1) && ReadPathFormat(0x0044D0D8, D_0044D0D8) &&
        ReadBytes(0x0044D070, &D_0044D070, 1) && ReadBytes(0x003F2060, D_003F2060, sizeof(D_003F2060)) &&
        ReadText(0x0044B290, D_0044B290) && ReadText(0x0044B2A8, D_0044B2A8) && ReadText(0x0044B2B8, D_0044B2B8) &&
        ReadText(0x0044B2D0, D_0044B2D0) && ReadText(0x0044B2E0, D_0044B2E0) && ReadText(0x0044B2F0, D_0044B2F0) &&
        ReadFormat(0x0044D160, D_0044D160, 0) && ReadFormat(0x0044D170, D_0044D170, 0) &&
        ReadFormat(0x0044D178, D_0044D178, 0) && ReadText(0x0044D188, D_0044D188)) {
        return 1;
    }
    SDL_LogError(SDL_LOG_CATEGORY_APPLICATION,
                 "The game's program doesn't have its data where the port expects it. The port needs the NTSC-U "
                 "version, SLUS-21503");
    return 0;
}
