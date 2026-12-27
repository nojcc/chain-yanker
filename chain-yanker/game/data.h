/* The game's data: the tables, names and addresses that are part of its executable. None are in
 * this repository. Game_LoadData loads all of it from the player's copy, to the addresses that it
 * has on the PS2. This declares what the port's own code uses and what Game_LoadData checks. A
 * symbol's name is its address. */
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

/* FileNameFromObjId: the folder for each kind of object. */
enum { OBJECT_KIND_COUNT = 7 };
extern char* D_003C3BF8[OBJECT_KIND_COUNT];

/* func_0030D5C8: pairs of an object's id and its place in D_00752C38. An id of
 * 0xFFFF ends them. */
extern int* D_003C3CC4;
enum { LOADED_FILE_COUNT = 0x2B };

/* func_0030D358 and func_002A5BB8: what the id data is called in a language's file. */
extern char D_00450540[GAME_TEXT_SIZE], D_0044AD58[GAME_TEXT_SIZE];

/* func_0031CC48: the format of the path of a room's file. System_initPools: what the sizes of a room's lists are
 * called in it. MoveObj: the line that it prints. */
extern char D_00450EC0[GAME_TEXT_SIZE], D_0044AD60[GAME_TEXT_SIZE], D_00450AF8[GAME_TEXT_SIZE];

/* func_002A5EC0: what the lists of enemies and objects are called in it. */
extern char D_0044AD68[GAME_TEXT_SIZE], D_0044AD70[GAME_TEXT_SIZE];

/* func_0031D1B0: what the scenery is called in a room's file, and inside of that its textures, in either of two
 * formats, and its models. */
extern char D_00450EF0[GAME_TEXT_SIZE], D_00450EF8[GAME_TEXT_SIZE], D_00450F00[GAME_TEXT_SIZE],
    D_00450F08[GAME_TEXT_SIZE];

/* LightData_Load: what the light is called in a room's file, what that is if there's none (an empty text), and what it
 * starts with.
 * func_002D6F40: what the two tables of areas for it are called. */
extern char D_0044D248[GAME_TEXT_SIZE], D_0044D250[GAME_TEXT_SIZE], D_0044D258[GAME_TEXT_SIZE],
    D_0044D260[GAME_TEXT_SIZE], D_0044D268[GAME_TEXT_SIZE];

/* func_001FF858: another name that every folder answers to, the archive, and the
 * list of the files in it. */
extern char D_0042C6B0[GAME_TEXT_SIZE], D_0042C6B8[GAME_TEXT_SIZE], D_0042C6C8[GAME_TEXT_SIZE];

/* func_001FFA68: what separates the folders in a path. */
extern char D_0042C750[GAME_TEXT_SIZE];

/* func_00150AA8: the formats of the lines it prints. */
extern char D_0041ECC0[GAME_TEXT_SIZE], D_0041ECD8[GAME_TEXT_SIZE], D_0041ED08[GAME_TEXT_SIZE],
    D_0041ED28[GAME_TEXT_SIZE], D_0041ED48[GAME_TEXT_SIZE];

/* cIDManager_setIDData: what layouts and textures are called in a file. */
extern char D_0044AF70[GAME_TEXT_SIZE];

/* cIDManager_getLocalFileName: the formats of the paths for each language, which take a
 * name. */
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

/* Loads the data, and clears the game's other variables. The executable's code is never loaded.
 * Copy::OpenGame has to open the player's copy first. Returns 0, after logging why, if the data
 * isn't what the port expects. */
int Game_LoadData(void);

/* func_00107F58: what the player's model and textures are called in his file, and some of his meshes. A name has up to
 * eight letters. */
enum { NAME_SIZE = 8 };
extern char D_0041B808[NAME_SIZE], D_0041B810[NAME_SIZE], D_0041B818[NAME_SIZE], D_0041B820[NAME_SIZE],
    D_0041B828[NAME_SIZE], D_0041B830[NAME_SIZE], D_0041B838[NAME_SIZE], D_0041B840[NAME_SIZE], D_0041B848[NAME_SIZE],
    D_0041B850[NAME_SIZE], D_0041B858[NAME_SIZE], D_0041B860[NAME_SIZE], D_0041B868[NAME_SIZE], D_0041B870[NAME_SIZE],
    D_0041B878[NAME_SIZE], D_0041B880[NAME_SIZE], D_0041B888[NAME_SIZE], D_0041B890[NAME_SIZE], D_0041B898[NAME_SIZE];

#endif
