#include "game/outside.h"

#include <stddef.h>

#include <SDL3/SDL_log.h>

Outside D_003BD930, D_00585038, D_00586C00, D_005E6900, D_005E7510, D_005E79D0, D_005E80E0, D_005E8640;
Outside* D_003C2558;

/* Logs a function's name the first time it's called. */
#define LEFT_OUT(name)                                                                                                 \
    do {                                                                                                               \
        static int called;                                                                                             \
        if (!called) {                                                                                                 \
            called = 1;                                                                                                \
            SDL_Log("Not in the port yet: %s", #name);                                                                 \
        }                                                                                                              \
    } while (0)

/* The memory card's screens, the fonts and the messages */
static Outside sLoadScreen, sFont, sMessages;
Outside* D_003C2648 = &sLoadScreen;
void* D_003C2380 = &sFont;
unsigned char* D_003C23A4 = (unsigned char*)&sMessages;

/* Names and messages that are only passed on. */
char D_0044C048[1], D_0044C068[1], D_004504D8[1], D_00450518[1], D_00450530[1], cEvent_nullStr00[1], D_0044AF20[1],
    D_0044AF28[1], D_0044AF30[1];

#define NOTHING(name, parameters)                                                                                      \
    void name parameters {                                                                                             \
        LEFT_OUT(name);                                                                                                \
    }

/* Returns 0: idle, done or none. */
#define ZERO(name, parameters)                                                                                         \
    int name parameters {                                                                                              \
        LEFT_OUT(name);                                                                                                \
        return 0;                                                                                                      \
    }

/* The I/O processor and its modules */
NOTHING(func_002BE028, (void* owner))             /* restart it */
NOTHING(FileLoader_readWholeFile, (void* loader)) /* read the module archive */
ZERO(func_002BE240, (void* loader, char* path, int size, int data))
NOTHING(func_002BE4E8, (void* loader)) /* free the archive */
NOTHING(func_0030D1F8, (void))         /* start timer 0 */

/* Pads */
NOTHING(func_002BDBD0, (void* vibration)) /* play a vibration sequence */

/* Sound effects at a place in the world: whether something is in the way, whether it's in a
 * part of the level with its own sound, and how far and in which direction it is */
char D_00747B20[1];
ZERO(func_00308DA8, (void* unused, struct cVec* from, struct cVec* to))
ZERO(cSndSeVoice_ckHitSet, (struct cSnd * sound, float* place))
void cSnd_CalcListenerPanDist(void* voice, struct cVec* place, short* distance, short* angle) {
    const short ahead = 90;
    (void)voice;
    (void)place;
    LEFT_OUT(cSnd_CalcListenerPanDist);
    if (distance != NULL) {
        *distance = 0;
    }
    if (angle != NULL) {
        *angle = ahead;
    }
}

/* The effects of a bank that CRI's library plays: 0 if it doesn't load them */
ZERO(cSeData_PrepareDecode, (struct cSeData * d))

/* Music with several tracks that play together: CRI's AIX. The first two would start it, so
 * no node ever has one, and the others are never called with one. */
ZERO(func_00374360, (void* node, int partition, void* entry))
ZERO(func_00374508, (void* node, int partition, void* entry))
NOTHING(ClearSequenceNode_374318, (void* node))
NOTHING(func_00374548, (void* node))
NOTHING(func_00374570, (void* node))
NOTHING(func_00374598, (void* node))
NOTHING(func_003745C0, (void* node, int kind, float volume, int track))
NOTHING(func_00374720, (void* node, float to, float time, int track))
ZERO(func_003748A8, (void* node))

/* Music in memory, and music that depends on the place or the fight */
NOTHING(func_0032BDC0, (int player, int memory, int file))
NOTHING(cSndBgmNode_Fade, (struct cSndBgmNode * node))
NOTHING(func_002CCD80, (struct cSndBgmNode * node))
NOTHING(func_002D0EA0, (struct cSnd * sound))
int* cSnd_GetBgmLinkPtr(struct cSnd* sound, int index) {
    LEFT_OUT(cSnd_GetBgmLinkPtr);
    return NULL;
}
int* cSnd_GetBgmEntryPtr(struct cSnd* sound, int index) {
    LEFT_OUT(cSnd_GetBgmEntryPtr);
    return NULL;
}

/* Movies: none is ever playing */
NOTHING(MoviePool_init, (void* movie))
ZERO(cMovie_Start, (void* movie, int id, int arg))
ZERO(cMovie_GetStatus, (void* movie, unsigned int handle))
NOTHING(cMovie_Stop, (void* movie, unsigned int handle))
NOTHING(func_002B4A50, (void* movie))
NOTHING(func_002B4BC0, (void* movie))

/* Modules that the game loads, of which the memory card's is the first */
NOTHING(func_002BE6E8, (void* modules))
NOTHING(SlotIds_sendSetup, (void* card))
NOTHING(cMc_DllLoad, (void* card, int pump))
NOTHING(cMc_DllRelease, (void* card))
NOTHING(func_0, (void* unused)) /* the module's own function */

/* Fonts, menus and messages */
NOTHING(func_002A4970, (void* font))
NOTHING(cMenu_loadDataTables, (void* menu))
NOTHING(func_00299348, (void* messages))
NOTHING(func_0015FD98, (void* display))
NOTHING(ClearWordPair_201AD0, (void* pair))
NOTHING(Obj0000_Clear_Bytes_D_003C2554_D_003C2555_2B6598, (void* unused))
NOTHING(func_003A6A20, (const char* format, ...)) /* print */

/* The parts of a layout that aren't pictures: text, windows and icons */
ZERO(cMessage_create, (void* messages, int id, int a, int b, int c))
NOTHING(cFont_setTextureAddr, (void* font, int number, void* image, void* palette))
NOTHING(cMessDrawFont_setEnvInit, (void* environment))
NOTHING(func_002AF6A8, (void* environment, int a, int b))
NOTHING(cIDBase_transSprite, (void* layout, void* draw, void* entry))
NOTHING(cIDBase_transText, (void* layout, void* entry))
NOTHING(cIDBase_transIcon, (void* layout, void* entry))
NOTHING(cIDBase_transPanel, (void* layout, void* entry))

/* What the title screen leads to */
NOTHING(cCoreSave_gameInit, (struct cCoreSave * save)) /* the player's progress in a new game */
NOTHING(cSaveLoad_openLoad, (void* card))
NOTHING(cSubScr_SubScrOn, (void* screen, int id, unsigned char a, unsigned char b)) /* the options are one */
NOTHING(cScenario_beginRoomJump_2C4548, (struct cScenario * scenario, unsigned short room, const struct cVec* place,
                                         float angle, unsigned char a, unsigned int b, unsigned char c))
