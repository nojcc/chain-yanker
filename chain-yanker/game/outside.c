#include "game/outside.h"

#include <stddef.h>

#include "bindings/system.h"

struct cModel;
struct cSndBgmNode;

/* scripts/left_out.py makes docs/left-out.md from the comments below: the one above a group says what the
 * group is for, and the one after a function says what the game's own version does. */

/* Logs a function's name the first time it's called. */
#define LEFT_OUT(name)                                                                                                 \
    do {                                                                                                               \
        static int called;                                                                                             \
        if (!called) {                                                                                                 \
            called = 1;                                                                                                \
            Ps2_LogLeftOut(#name);                                                                                     \
        }                                                                                                              \
    } while (0)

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

/* The I/O processor and the modules that the game loads. The port has code of its own in place of all this, so
 * nothing is missing */
NOTHING(func_002BE028, (void* owner))                               /* restarts the I/O processor */
NOTHING(FileLoader_readWholeFile, (void* loader))                   /* reads the archive that has the modules */
ZERO(func_002BE240, (void* loader, char* path, int size, int data)) /* starts a module */
NOTHING(func_002BE4E8, (void* loader))                              /* frees the archive */
NOTHING(func_0030D1F8, (void))                                      /* starts the timer that measures a frame */
NOTHING(func_002BE6E8, (void* modules))      /* clears the list of modules with code of the game */
NOTHING(func_002BE818, (void* modules))      /* frees the module of the room */
NOTHING(SlotIds_sendSetup, (void* card))     /* gives the memory card's module its settings */
NOTHING(cMc_DllLoad, (void* card, int pump)) /* loads the memory card's module */
NOTHING(func_0, (void* unused))              /* starts the memory card's module */
NOTHING(cMc_DllRelease, (void* card))        /* frees the memory card's module */
char cEvent_nullStr00[1];                    /* what func_0 is called with, address 0 in the original */

/* The player */
NOTHING(pl00_DiscardWeapon, (void* player))   /* makes the player drop a weapon */
NOTHING(pl00_DiscardThrowObj, (void* player)) /* makes the player drop what can be thrown */
ZERO(pl00_CkSubScreen, (void* player))        /* finds whether the player can open the menu */
ZERO(func_002C8EF8, (void* moves))            /* finds the table of the player's moves */
NOTHING(cModel_setTextureExchange, (void* model, int textures, int others, int number)) /* gives him other textures */
NOTHING(func_00100870, (void* pieces))                           /* sets up how the pieces at his waist hang */
NOTHING(func_00107C68, (void* pieces, void* work, void* solids)) /* moves the solids for them */
NOTHING(cPartner_moveHover, (void* pieces))                      /* lets them swing */
NOTHING(KillEffect, (void* object, int id, int mode))            /* ends an effect that belongs to an object */

/* Enemies */
NOTHING(cEmManage_reset, (void* enemies))                      /* removes every enemy when a new game starts */
NOTHING(func_00290230, (void* enemies))                        /* removes every enemy when a room starts */
NOTHING(cEmManage_Main, (void* enemies))                       /* moves the enemies */
NOTHING(cEmSetParam_roomInit, (void* list))                    /* forgets the last room's list of enemies */
NOTHING(cEmSetParam_setEmData, (void* list, const void* data)) /* makes the enemies in a room's list */

/* Hits and damage */
NOTHING(func_001FDEA8, (void* damage))    /* clears the lists of hits when a new game starts */
NOTHING(func_001FDF88, (void* damage))    /* clears the lists of hits when a room starts */
NOTHING(func_001FDFD8, (void* damage))    /* goes on with the hits, and holds the game still for a moment after one */
NOTHING(InitPools_1FDFA8, (void* damage)) /* clears the lists of hits when a room ends */

/* Collisions */
NOTHING(func_002B8B50, (void* collisions))        /* sets up which kinds of objects can touch */
NOTHING(func_002B9D58, (void* collisions))        /* finds the objects that touch */
NOTHING(RecPool_dispatchUsed, (void* collisions)) /* empties the list of objects that can touch when a room ends */
ZERO(arrayFree, (void* collisions))               /* frees that list */
NOTHING(func_00134690, (struct cCollisionSolidManage * solids)) /* clears the list of what can't be walked through */
NOTHING(func_00130700,
        (void* room, int* ids, unsigned int idMax, unsigned int* idCount)) /* finds the solid objects on a line */
NOTHING(ListOwner_updateFollowFocus, (void* ground)) /* goes on with the floors and walls that move */

/* Finding a way through a room */
NOTHING(func_002A6C78, (struct cGame * game))           /* clears the list of who is looking for a way */
NOTHING(func_002A6FF8, (struct cGame * game))           /* goes on looking for a way */
NOTHING(func_0031BE78, (void* paths))                   /* forgets the last room's map of ways */
NOTHING(func_0031C1D0, (void* paths, const void* data)) /* takes the map of ways in a room's file */

/* A room's objects and scenery */
NOTHING(func_002A71B0, (void))                                 /* finds one of the tables in a room's file */
NOTHING(cOmSetParam_setOmData, (void* list, const void* data)) /* makes the objects in a room's list */
NOTHING(func_00307A60, (void* hidden))                /* finds the scenery that can hide the player from the camera */
NOTHING(func_00307B28, (void* hidden))                /* hides that scenery when it does */
NOTHING(func_0030F8B0, (void))                        /* removes the objects that asked for it */
NOTHING(Trans_Clipmatrix_set, (void))                 /* works out what the camera can see */
NOTHING(func_0031A018, (void* object, int mode))      /* removes a part of the scenery */
NOTHING(func_0031D2F8, (char* object, int number))    /* gets a part in the background ready for its own program */
NOTHING(cModel_Trans_screen, (struct cModel * model)) /* draws an object at a place on the screen */
int func_001F8AD8(void* box, void* matrix) { /* finds whether something is in front of the camera. The answer is always
                                                yes, because a wide picture shows more than the original's */
    LEFT_OUT(func_001F8AD8);
    return 1;
}

/* The bones of models */

/* Files for enemies and objects, which load while the game runs */
NOTHING(ResetSlotArray_1FE6C8, (void* files, void* heap))               /* clears a list of these files */
ZERO(cDataManager_addPinnedData, (void* files, int number, void* data)) /* adds a file that stays loaded */
NOTHING(cDataManager_clear, (void* files))                              /* frees these files when a room ends */
NOTHING(func_001FE748, (void* files))                                   /* goes on loading these files */

/* Cameras and light */
ZERO(cAreaCamManager_SetData, (void* cameras, const void* data)) /* takes the camera's places in a room's file */
NOTHING(cAreaCamManager_easeCamera,
        (void* cameras, void* camera))     /* moves the camera nearer or further by where the player is */
NOTHING(cCamera_stepState, (void* camera)) /* moves the camera with the player */

/* Effects such as dust and sparks */
ZERO(func_00150C10, (void* textures, void* data, int mode)) /* takes a file of textures */
NOTHING(func_001509A0, (void* packets))                     /* makes packets for the graphics chip */
NOTHING(InitEspWork, (void))                                /* clears the list of effects */
NOTHING(InitEmitterWork, (void))                            /* clears the list of what makes effects */
NOTHING(func_00305A68, (void* effects))                     /* clears both lists and takes the data for a room */
NOTHING(func_00305B90, (void* effects))                     /* removes the effects when a room ends */
NOTHING(MoveEffect, (void))                                 /* moves the effects */
NOTHING(TransEsp, (void))                                   /* draws the effects */

/* Events, doors and what a place in a room does */
NOTHING(ResetObjectState_2962B0, (void* event))             /* clears the event */
NOTHING(func_00296530, (void* event))                       /* goes on with the event */
NOTHING(func_00296350, (void* event))                       /* ends the event when a room ends */
NOTHING(cScenario_moveFrame, (struct cScenario * scenario)) /* calls what an event does before the rest of the frame */
ZERO(cScenario_checkEnd, (struct cScenario * scenario))     /* ends the level when that was asked for */
NOTHING(cScenario_endMess, (struct cScenario * scenario))   /* ends the messages when the player dies */
NOTHING(func_002C0F90, (void* places))                      /* takes the list of these places in a room's file */
NOTHING(func_002C1618, (void* places))                      /* finds the place that the player is at */
NOTHING(SlotOwner_freeSlots, (void* places))                /* frees what these places had */
NOTHING(cActionButton_resetEntries, (void* button))         /* forgets what the action button could do */

/* What's on the screen during a level: the gauges and counters */
NOTHING(DispMgr_reset, (void* screen))            /* clears all of it when a new game starts */
NOTHING(cHookList_callAll, (void* screen))        /* clears all of it when a room starts */
NOTHING(cPlayer_resetWorkRecords, (void* screen)) /* clears a part of it when a room ends */
NOTHING(func_00140E58, (void* screen))            /* goes on with all of it */
NOTHING(func_001410A8, (void* screen))            /* draws all of it */

/* Menus, the options among them */
NOTHING(cMenu_loadDataTables, (void* menu)) /* finds the tables for messages and menus */
NOTHING(func_0015FD98, (void* menus))       /* sets up the menus */
NOTHING(func_0015FEE0, (void* menus))       /* closes every menu when a room starts */
NOTHING(cSubScr_SubScrOn, (void* menus, int id, unsigned char a, unsigned char b)) /* opens a menu */
NOTHING(func_001601D8, (void* menus))                                              /* goes on with the open menu */
NOTHING(func_00160B90, (void* menus))                                              /* draws the open menu */
NOTHING(Tramp_func_0015FF10_001612A8_1612A8, (void* menus)) /* closes the menus when a room ends */

/* Loading, saving and checkpoints */
NOTHING(cCoreSave_gameInit, (struct cCoreSave * save))   /* sets the player's progress for a new game */
NOTHING(cCoreSave_spawnItems, (struct cCoreSave * save)) /* puts back the items that were left in a room */
NOTHING(func_002BF130, (void* screen))                   /* sets up the screen for loading and saving */
NOTHING(func_002BF150, (void* screen))                   /* closes that screen when a room starts */
NOTHING(cSaveLoad_openLoad, (void* screen))              /* opens that screen to load a game */
NOTHING(func_002BF2D0, (void* screen))                   /* goes on with that screen */
NOTHING(WorkArea_clear, (void* checkpoint))              /* clears the checkpoint */
NOTHING(func_002BF8F8, (void* checkpoint))               /* sets the checkpoint at the start of a room */
NOTHING(func_002BF948, (void* checkpoint))               /* goes back to the checkpoint when the player continues */
NOTHING(func_002C0038, (void* checkpoint))               /* takes the progress back from the checkpoint in some rooms */
NOTHING(func_002BEBC8, (void* rooms, int room))          /* chooses the part of the progress that is about a room */

/* Fonts, messages and text */
NOTHING(func_002A4970, (void* font))            /* sets up the font */
NOTHING(cFont_setMessageTextures, (void* font)) /* takes the textures for a room's messages */
NOTHING(cFont_setTextureAddr, (void* font, int number, void* image, void* palette)) /* takes the textures of a font */
NOTHING(func_00299348, (void* texts))                                               /* clears the texts */
NOTHING(func_002993A0, (void* texts))                                               /* finds a room's texts */
NOTHING(func_00299860, (void))                                                      /* does nothing either */
NOTHING(cMessage_initWinList, (void* messages))                                     /* clears the messages */
ZERO(cMessage_create, (void* messages, int id, int a, int b, int c))                /* opens a message */
NOTHING(cMessage_updateAll, (void* messages))                                       /* goes on with the messages */
NOTHING(func_002AF028, (void* messages))                                            /* draws the messages */
NOTHING(cMessDrawFont_setEnvInit, (void* environment))                              /* sets how a text is drawn */
NOTHING(func_002AF6A8, (void* environment, int a, int b))                           /* sets where a text is drawn */
NOTHING(cIDBase_transText, (void* layout, void* entry))                             /* draws a layout's text */

/* Parts of a layout that aren't pictures. The title screen's has none */
NOTHING(cIDBase_transSprite, (void* layout, void* draw, void* entry)) /* draws a set of sprites */
NOTHING(cIDBase_transIcon, (void* layout, void* entry))               /* draws an icon */
NOTHING(cIDBase_transPanel, (void* layout, void* entry))              /* draws a window */

/* What covers the game: the picture while it loads, and a message */
NOTHING(Obj0000_Clear_Bytes_D_003C2554_D_003C2555_2B6598, (void* loading)) /* says that no picture is shown */
NOTHING(cNowLoading_executeTask, (void* loading))                          /* shows the picture while a room loads */
NOTHING(cNowLoading_exitTask, (void* loading))                             /* ends that picture */
NOTHING(func_002A6DA8, (struct cGame * game)) /* shows a message while no pad is connected */

/* Sounds at a place in a room */
NOTHING(InitSubsystemGroup_2CA518,
        (struct cSnd * sound)) /* moves the listener with the camera, and goes on with the places that have sounds */
ZERO(func_00308DA8,
     (void* unused, struct cVec* from, struct cVec* to))        /* finds whether something is in the way of a sound */
ZERO(cSndSeVoice_ckHitSet, (struct cSnd * sound, float* place)) /* finds whether a place has a sound of its own */
void cSnd_CalcListenerPanDist(void* voice, struct cVec* place, short* distance,
                              short* angle) { /* works out how far a sound is, and from where it comes */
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

/* Sound effects that CRI's library plays, and reverb */
ZERO(cSeData_PrepareDecode, (struct cSeData * d))              /* loads a bank's effects of this kind */
NOTHING(cSnd_loadSoundGroup, (struct cSnd * sound, int group)) /* sets the reverb of a room */

/* Music that's in memory, or that depends on the place or the fight */
NOTHING(cSnd_BgmStageChange, (struct cSnd * sound))    /* fades out the last room's music */
NOTHING(func_002D0EA0, (struct cSnd * sound))          /* changes the music with the place and the fight */
NOTHING(cSndBgmNode_Fade, (struct cSndBgmNode * node)) /* goes on with such a change */
NOTHING(func_002CCD80, (struct cSndBgmNode * node))    /* sets the volume of each track by the fight */
int* cSnd_GetBgmLinkPtr(struct cSnd* sound,
                        int index) { /* finds an entry in one of the lists behind the table of music */
    LEFT_OUT(cSnd_GetBgmLinkPtr);
    return NULL;
}
int* cSnd_GetBgmEntryPtr(struct cSnd* sound, int index) { /* finds an entry in another of those lists */
    LEFT_OUT(cSnd_GetBgmEntryPtr);
    return NULL;
}
NOTHING(func_0032BDC0, (int player, int memory, int file)) /* plays music from memory */

/* Music with several tracks that play together: CRI's AIX. The first two would start it, so no node ever has one,
 * and the others are never called with one */
ZERO(func_00374360, (void* node, int partition, void* entry))           /* plays it from a file */
ZERO(func_00374508, (void* node, int partition, void* entry))           /* plays it from memory */
NOTHING(ClearSequenceNode_374318, (void* node))                         /* clears it */
NOTHING(func_00374548, (void* node))                                    /* stops it */
NOTHING(func_00374570, (void* node))                                    /* pauses it */
NOTHING(func_00374598, (void* node))                                    /* goes on */
NOTHING(func_003745C0, (void* node, int kind, float volume, int track)) /* sets a track's volume */
NOTHING(func_00374720, (void* node, float to, float time, int track))   /* fades a track */
ZERO(func_003748A8, (void* node))                                       /* whether it's over */

/* For the game's developers */
NOTHING(func_003A6A20, (const char* format, ...)) /* prints to their computer */
NOTHING(ClearWordPair_201AD0, (void* demo))       /* starts the demo for a trade show */
NOTHING(cE3_exec, (void* demo))                   /* runs it */
