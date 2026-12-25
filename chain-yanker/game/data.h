/* The tables and names that the port's code uses and that are part of the game's
 * executable. None are in this repository: Game_LoadData reads them from the player's
 * copy, by their addresses there. A symbol's name is its address. */
#ifndef GAME_DATA_H
#define GAME_DATA_H

/* Longest text, with its end. The game copies paths to a buffer of this size. */
enum { GAME_TEXT_SIZE = 0x40 };

/* func_0030D358 and func_0030D5C8: the files that the startup loads. The first is
 * NULL. */
enum { STARTUP_FILE_COUNT = 11 };
extern char* D_003C3BC8[STARTUP_FILE_COUNT];

/* FileBuf_init: the two debug fonts. */
extern char D_0044E030[GAME_TEXT_SIZE], D_0044E040[GAME_TEXT_SIZE];

/* FileNameFromObjId: the folder for each kind of object, and the digits. */
enum { OBJECT_KIND_COUNT = 7, DIGIT_COUNT = 16 };
extern char* D_003C3BF8[OBJECT_KIND_COUNT];
extern char D_003C3C18[DIGIT_COUNT];

/* func_0030D5C8: pairs of an object's id and its place in D_00752C38. An id of
 * 0xFFFF ends them. */
extern int* D_003C3CC4;
enum { LOADED_FILE_COUNT = 0x2B };

/* func_0030D358: what the id data is called in a language's file. */
extern char D_00450540[GAME_TEXT_SIZE];

/* func_001FF858: another name that every folder answers to, the archive, and the
 * list of the files in it. */
extern char D_0042C6B0[GAME_TEXT_SIZE], D_0042C6B8[GAME_TEXT_SIZE], D_0042C6C8[GAME_TEXT_SIZE];

/* func_001FFA68: what separates the folders in a path. */
extern char D_0042C750[GAME_TEXT_SIZE];

/* func_0030F348, a Mersenne Twister: where it is in its numbers, and the two values
 * it combines them with. */
extern int D_003C3D08;
extern unsigned int D_003C3D10[2];

/* PadRec_update: for each bit of a PadRec's words, the buttons that set it. The
 * first is for Japanese and the second for every other language. */
enum { PAD_BIT_COUNT = 64 };
extern unsigned int D_003C3D50[PAD_BIT_COUNT], D_003C3E50[PAD_BIT_COUNT];

/* The debug text's colours. */
enum { TEXT_COLOR_COUNT = 8 };
extern unsigned int D_003C3B60[TEXT_COLOR_COUNT];

/* func_0030B870: the address and the format of the buffer that's shown, and how far apart
 * the layers of the picture are, in sixteenths of a line. */
extern unsigned char D_003C3CC8[2];
extern int D_003C3CD0;

/* func_00150AA8: the formats of the lines it prints. */
extern char D_0041ECC0[GAME_TEXT_SIZE], D_0041ECD8[GAME_TEXT_SIZE], D_0041ED08[GAME_TEXT_SIZE],
    D_0041ED28[GAME_TEXT_SIZE], D_0041ED48[GAME_TEXT_SIZE];

/* func_0015E0A0: the graphics chip's number for each type of TIM2 image, from 1. */
enum { IMAGE_TYPE_COUNT = 5 };
extern int D_0041EE70[IMAGE_TYPE_COUNT];

/* func_0015E2E0: the same for another type of image. */
extern int D_0041EE88[IMAGE_TYPE_COUNT];

/* cIDBase_clear: a vector. ESLib_ESCatMullRom: a matrix. func_002C5EA8: where a layout's
 * textures go in video memory. */
extern float D_003BD880[4];
extern float D_0044E050[16];
extern int D_003C11B0;

/* cIDManager_setIDData: what layouts and textures are called in a file. */
extern char D_0044AF70[GAME_TEXT_SIZE];

/* cIDManager_getLocalFileName: the formats of the paths for each language, which take a
 * name. The first is only one character: what the
 * path has before it's formatted. */
extern char D_0044AF78;
extern char D_0044AF80[GAME_TEXT_SIZE], D_0044AF90[GAME_TEXT_SIZE], D_0044AFA8[GAME_TEXT_SIZE],
    D_0044AFC0[GAME_TEXT_SIZE], D_0044AFD8[GAME_TEXT_SIZE], D_0044AFF0[GAME_TEXT_SIZE], D_0044B008[GAME_TEXT_SIZE];

/* cSnd_LoadStartupBanks: the names of two banks of effects. */
extern char D_0044CE28[GAME_TEXT_SIZE], D_0044CE30[GAME_TEXT_SIZE];

/* cSeData_LoadFile and cSeData_CheckImage: the format of a bank's path, and what the file
 * starts with. cSeData_MakeFileName: the formats of the names of banks with a number, which
 * have a kind's name from the table first. */
enum { BANK_KIND_COUNT = 7 };
extern char D_0044CF68[GAME_TEXT_SIZE], D_0044CFB8[GAME_TEXT_SIZE];
extern char D_0044D010[GAME_TEXT_SIZE], D_0044D018[GAME_TEXT_SIZE];
extern char* D_003C3100[BANK_KIND_COUNT];

/* func_002CA220: what CRI's library makes the key to the music from. */
extern char D_0044CE20[GAME_TEXT_SIZE];

/* cBgmData_LoadNumbered: the paths of the two tables of music, by number. cBgmData_PrepareDecode:
 * those of the archives with the music, by number and, for the second, also by name. */
extern char D_0044D078[GAME_TEXT_SIZE], D_0044D088[GAME_TEXT_SIZE], D_0044D0B0[GAME_TEXT_SIZE],
    D_0044D0C0[GAME_TEXT_SIZE], D_0044D0D8[GAME_TEXT_SIZE];

/* cBgmData_Reset: what the name is before there is one. */
extern char D_0044D070;

/* func_00373FF0: a volume in tenths of a decibel for each from 0 to 127. */
enum { VOLUME_COUNT = 128 };
extern short D_003F2060[VOLUME_COUNT];

/* func_002B5028: the paths of the movies. */
extern char D_0044B290[GAME_TEXT_SIZE], D_0044B2A8[GAME_TEXT_SIZE], D_0044B2B8[GAME_TEXT_SIZE],
    D_0044B2D0[GAME_TEXT_SIZE], D_0044B2E0[GAME_TEXT_SIZE], D_0044B2F0[GAME_TEXT_SIZE];

/* func_002D3750: what it prints about a movie. */
extern char D_0044D160[GAME_TEXT_SIZE], D_0044D170[GAME_TEXT_SIZE], D_0044D178[GAME_TEXT_SIZE];

/* func_002D3D88: what an image starts with. */
extern char D_0044D188[GAME_TEXT_SIZE];

/* Reads all of them. Copy::OpenGame has to open the player's copy first. Returns 0,
 * after logging why, if the program doesn't have them where they should be. */
int Game_LoadData(void);

#endif
