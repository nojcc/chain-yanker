#include "game/outside.h"

#include <stddef.h>

#include "bindings/system.h"

struct cCollisionSolidManage;
struct cCoreSave;
struct cDvd;
struct cGame;
struct cModel;
struct cScenario;
struct cSeData;
struct cSnd;
struct cSndBgmNode;
struct cVec;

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

/* Returns 0: it worked. */
#define ZERO(name, parameters)                                                                                         \
    int name parameters {                                                                                              \
        LEFT_OUT(name);                                                                                                \
        return 0;                                                                                                      \
    }

/* Returns something that the game needs and that nothing can stand in for, so the program ends here. */
#define WAITS(type, name, parameters)                                                                                  \
    type name parameters {                                                                                             \
        Ps2_StopFor(#name);                                                                                            \
        return (type)0;                                                                                                \
    }
/* The same for one that writes its answer somewhere */
#define STOPS(name, parameters)                                                                                        \
    void name parameters {                                                                                             \
        Ps2_StopFor(#name);                                                                                            \
    }
#define OBJECT(name) WAITS(void*, name, (void))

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
WAITS(int, pl00_CkSubScreen, (void* player))  /* finds whether the player can open the menu */
WAITS(int, func_002C8EF8, (void* moves))      /* finds the table of the player's moves */
NOTHING(cModel_setTextureExchange, (void* model, int textures, int others, int number)) /* gives him other textures */
NOTHING(func_00100870, (void* pieces))                           /* sets up how the pieces at his waist hang */
NOTHING(func_00107C68, (void* pieces, void* work, void* solids)) /* moves the solids for them */
NOTHING(cPartner_moveHover, (void* pieces))                      /* lets them swing */
NOTHING(KillEffect, (void* object, int id, int mode))            /* ends an effect that belongs to an object */

/* The startup and the main loop. The decompilation has no C for these yet */
STOPS(func_0030AC40, (void))                /* the main loop, and what comes before its first frame */
WAITS(int, func_001FF858, (void* table))    /* loads the list of files */
STOPS(func_00201290, (struct cDvd * queue)) /* starts the next file in the queue */
WAITS(float, func_0030F518, (void))         /* a random number from 0 to 1 */
WAITS(int, func_00377FA0, (void))           /* the sound driver's random number */

/* Fades. The decompilation has no C for these yet */
NOTHING(func_003077B0, (void* fade)) /* sets a fade up */
NOTHING(classFADE_start, (void* fade, unsigned int kind, unsigned int state, unsigned int type, unsigned int from,
                          unsigned int to, unsigned int time)) /* starts one */
NOTHING(classFADE_kill, (void* fade))                          /* ends one */
WAITS(int, classFADE_status, (void* fade))                     /* how far one is */
NOTHING(func_00307388, (void* fade))                           /* draws one, and goes on to the next frame */

/* Pads. The decompilation has no C for this yet */
STOPS(func_0031B560, (void* pads, void* input, int pad)) /* turns what a pad sent into buttons and sticks */

/* Movies. The decompilation has no C for these yet */
STOPS(func_002B5028, (int initialize, int priority))        /* fills the lists of movies */
WAITS(int, func_002D3C78, (void* track, const char** clip)) /* starts a movie */
NOTHING(func_002B4A50, (void* movies))                      /* goes on with every movie */

/* Music. The decompilation has no C for these yet */
NOTHING(func_002CAF28, (struct cSnd * sound))   /* makes sounds quieter under a menu */
NOTHING(cSnd_BgmControl, (struct cSnd * sound)) /* goes on with every piece of music */

/* Sound effects. The decompilation has no C for these yet */
WAITS(int, cSndMemHeap_Alloc, (void* heap, int size)) /* takes a part of the sound processor's memory */
STOPS(func_002CABE8, (struct cSnd * sound))           /* loads the room's bank */
WAITS(int, cSndSeVoice_Setup,
      (void* voice, short bank, short number, int flags, int delay)) /* chooses the effect that plays */
WAITS(char*, SdeVmngOpenForIss, (void* effect))                      /* finds a voice for an effect */
WAITS(int, func_003781F8,
      (short distance, const void* effect, unsigned short* volume)) /* finds how loud an effect is from there */
WAITS(int, func_00378398,
      (short distance, const void* effect, unsigned short* value)) /* finds its other value for a distance */

/* The layouts, which show pictures such as the title's. The decompilation has no C for these yet */
WAITS(void*, cIDBase_getIDWork, (void* layout, int id))                        /* finds an entry by its number */
WAITS(int, func_002ACF30, (void* layouts, void* entries, int tag, int number)) /* gives entries back */
NOTHING(cIDBase_transTex, (void* layout, void* draw, void* entry))             /* draws an entry's picture */
NOTHING(func_002ABDC0, (void* layout, void* entry)) /* goes through the parts of an entry's texture */
WAITS(int, func_002AC6E0, (void* layout, float part, float* x, float* y, void* entry)) /* follows a curved path */
WAITS(int, func_002AC878, (void* layout, float part, float* x, float* y, void* entry)) /* follows a straight one */

/* Angles. The decompilation has no C for these yet */
WAITS(float, capVu0Sin, (float angle))        /* the sine of an angle */
WAITS(float, capVu0Cos, (float angle))        /* its cosine */
WAITS(float, capVu0Atan2, (float y, float x)) /* the angle of a direction */
WAITS(float, Adjust_theta, (float angle))     /* brings an angle into a half turn either way */

/* Going from room to room. The decompilation has no C for these yet */
STOPS(func_002A5EC0, (struct cGame * game)) /* starts a room */
STOPS(func_002A67D0, (struct cGame * game)) /* leaves one */
STOPS(func_002000F8, (void* door))          /* waits for the dark, and then leaves the room */

/* The rooms' own code. It's in modules on the disc, and the port never runs the code in them */
STOPS(func_002BE838, (void* modules, char* path, int slot)) /* loads a module, which adds its functions to the room */

/* The scenery. The decompilation has no C for these yet */
NOTHING(func_0031D3D0, (const void* record, int mesh, int index, unsigned char isPacked)) /* makes one part */
NOTHING(ObjTrans, (void))                                                                 /* draws every object */
STOPS(func_001501D0, (void* bone, int flags))                        /* works out where a part of a model is */
STOPS(func_00156D70, (void* to, void* from, void* last, float part)) /* mixes two matrices */
STOPS(MtxInverse, (float* to, float* from))                          /* turns a matrix around */
STOPS(Adjust_theta_vec, (float* angles))                          /* brings three angles into a half turn either way */
NOTHING(func_00155358, (void* node, void* packets, int unused))   /* fills in the packets of a mesh */
NOTHING(func_00154A90, (void* node, void* packets, int unused))   /* the same for one that bends */
NOTHING(func_00153B00, (void* model, void* node))                 /* sets how a mesh is drawn */
NOTHING(func_0014B810, (void* model, void* node, short priority)) /* queues it */
NOTHING(func_0014D0E8, (void* model)) /* makes the packet that goes ahead of a model's meshes */
NOTHING(func_00148690, (void* node, int priority, int textures, int mode)) /* chooses a mesh's textures */
WAITS(int, func_00148D30, (void* node, int priority))                      /* does that for a mesh that shines */

/* The camera and the light. The decompilation has no C for these yet */
NOTHING(cCamera_update, (void* camera))                          /* makes the camera's matrices */
WAITS(int, LightData_Load, (void* header))                       /* reads a room's light from its file */
NOTHING(cWorldLight_Light_curent_set, (void* light, int number)) /* chooses one of the room's settings */
NOTHING(cWorldLight_Move, (void* light))                         /* goes on with the light and the fog */

/* The player's model, and what he does. The decompilation has no C for these yet */
WAITS(int, func_00107F58, (void* player)) /* makes him */
NOTHING(func_00108AB0, (void* player))    /* goes on with him for a frame */
NOTHING(func_0031C5C0, (void))            /* puts him at the place where the room starts */
WAITS(int, cModel_setupModel,
      (void* model, char* script, char* textures, void* arena, int isPacked))  /* makes a model with bones */
WAITS(int, func_00149C20, (struct cModel * model, const void* mesh))           /* makes the bones */
NOTHING(cModel_Tag_set_rate, (struct cModel * model, int priority, int isFar)) /* queues its meshes */

/* The floor and the walls. The decompilation has no C for these yet */
WAITS(int, ChkLine,
      (void* from, void* to, void* hit, void* normal, int mask, int exclude, void* infos, int maxFaces, int count,
       int ids, int idMax, int idCount, int single))        /* finds the first of them between two places */
WAITS(int, func_001361A0, (void* corners, void* place))     /* finds whether a place is inside a square */
NOTHING(func_0012F750, (void* grid, unsigned short number)) /* checks one of them */

/* The player's motions. The decompilation has no C for these yet */
WAITS(int, setMotionInfo,
      (void* object, void* motion, void* sequence, unsigned int blend, float step, float start,
       unsigned short flags))                           /* starts a motion */
WAITS(int, moveMotion, (void* object))                  /* goes on with a motion, and says whether it's over */
WAITS(float, func_00156508, (unsigned int half))        /* reads a number of 16 bits */
STOPS(func_00156550, (float* to, void* from))           /* reads three of them */
NOTHING(IK_InverseKinematics, (void* ik, void* object)) /* bends the legs so that the feet are on the floor */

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
WAITS(int, arrayFree, (void* collisions))         /* frees that list */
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
WAITS(int, func_001F8AD8, (void* box, void* matrix))  /* finds whether something is in front of the camera */

/* Files for enemies and objects, which load while the game runs */
NOTHING(func_001FE748, (void* files)) /* goes on loading these files */

/* Cameras and light */
WAITS(int, cAreaCamManager_SetData, (void* cameras, const void* data)) /* takes the camera's places in a room's file */
NOTHING(cAreaCamManager_easeCamera,
        (void* cameras, void* camera))     /* moves the camera nearer or further by where the player is */
NOTHING(cCamera_stepState, (void* camera)) /* moves the camera with the player */

/* Effects such as dust and sparks */
WAITS(int, func_00150C10, (void* textures, void* data, int mode)) /* takes a file of textures */
NOTHING(func_001509A0, (void* packets))                           /* makes packets for the graphics chip */
NOTHING(InitEspWork, (void))                                      /* clears the list of effects */
NOTHING(InitEmitterWork, (void))                                  /* clears the list of what makes effects */
NOTHING(func_00305A68, (void* effects))                           /* clears both lists and takes the data for a room */
NOTHING(func_00305B90, (void* effects))                           /* removes the effects when a room ends */
NOTHING(MoveEffect, (void))                                       /* moves the effects */
NOTHING(TransEsp, (void))                                         /* draws the effects */

/* Events, doors and what a place in a room does */
NOTHING(ResetObjectState_2962B0, (void* event))             /* clears the event */
NOTHING(func_00296530, (void* event))                       /* goes on with the event */
NOTHING(func_00296350, (void* event))                       /* ends the event when a room ends */
NOTHING(cScenario_moveFrame, (struct cScenario * scenario)) /* calls what an event does before the rest of the frame */
WAITS(int, cScenario_checkEnd, (struct cScenario * scenario)) /* ends the level when that was asked for */
NOTHING(cScenario_endMess, (struct cScenario * scenario))     /* ends the messages when the player dies */
NOTHING(func_002C0F90, (void* places))                        /* takes the list of these places in a room's file */
NOTHING(func_002C1618, (void* places))                        /* finds the place that the player is at */
NOTHING(SlotOwner_freeSlots, (void* places))                  /* frees what these places had */
NOTHING(cActionButton_resetEntries, (void* button))           /* forgets what the action button could do */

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
WAITS(int, cMessage_create, (void* messages, int id, int a, int b, int c))          /* opens a message */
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
WAITS(int, func_00308DA8,
      (void* unused, struct cVec* from, struct cVec* to)) /* finds whether something is in the way of a sound */
WAITS(int, cSndSeVoice_ckHitSet, (struct cSnd * sound, float* place)) /* finds whether a place has a sound of its own */

/* Sound effects that CRI's library plays, and reverb */
WAITS(int, cSeData_PrepareDecode, (struct cSeData * d))        /* loads a bank's effects of this kind */
NOTHING(cSnd_loadSoundGroup, (struct cSnd * sound, int group)) /* sets the reverb of a room */

/* Music that's in memory, or that depends on the place or the fight */
NOTHING(cSnd_BgmStageChange, (struct cSnd * sound))    /* fades out the last room's music */
NOTHING(func_002D0EA0, (struct cSnd * sound))          /* changes the music with the place and the fight */
NOTHING(cSndBgmNode_Fade, (struct cSndBgmNode * node)) /* goes on with such a change */
NOTHING(func_002CCD80, (struct cSndBgmNode * node))    /* sets the volume of each track by the fight */
WAITS(int*, cSnd_GetBgmLinkPtr,
      (struct cSnd * sound, int index)) /* finds an entry in one of the lists behind the table of music */
WAITS(int*, cSnd_GetBgmEntryPtr, (struct cSnd * sound, int index)) /* finds an entry in another of those lists */
NOTHING(func_0032BDC0, (int player, int memory, int file))         /* plays music from memory */

/* Music with several tracks that play together: CRI's AIX. The first two would start it, so no node ever has one,
 * and the others are never called with one */
WAITS(int, func_00374360, (void* node, int partition, void* entry))     /* plays it from a file */
WAITS(int, func_00374508, (void* node, int partition, void* entry))     /* plays it from memory */
NOTHING(ClearSequenceNode_374318, (void* node))                         /* clears it */
NOTHING(func_00374548, (void* node))                                    /* stops it */
NOTHING(func_00374570, (void* node))                                    /* pauses it */
NOTHING(func_00374598, (void* node))                                    /* goes on */
NOTHING(func_003745C0, (void* node, int kind, float volume, int track)) /* sets a track's volume */
NOTHING(func_00374720, (void* node, float to, float time, int track))   /* fades a track */
WAITS(int, func_003748A8, (void* node))                                 /* whether it's over */

/* For the game's developers */
NOTHING(func_003A6A20, (const char* format, ...)) /* prints to their computer */
NOTHING(ClearWordPair_201AD0, (void* demo))       /* starts the demo for a trade show */
NOTHING(cE3_exec, (void* demo))                   /* runs it */

/* Sequences of notes, and sounds that are streamed from the disc. Nothing in the port starts one. */
NOTHING(rexeCmdExec, (void* request))            /* follows a request for a sound that's playing */
NOTHING(rexeCtlOpen, (void* request))            /* starts a sound from the disc */
NOTHING(BuildSlotEntry_376200, (void* request))  /* follows a request for a sequence that's playing */
NOTHING(SndSlot_startFromDesc, (void* request))  /* starts a sequence */
NOTHING(ClearInvalidEntry_376400, (void* slot))  /* ends one that has nothing left */
NOTHING(ssqCtlPodMain, (void* slot))             /* goes on with one */
NOTHING(ssqCtlTrkControl, (void* slot))          /* goes on with its tracks */
NOTHING(UpdateSlotState_3767B0, (void* slot))    /* works out whether it's over */
NOTHING(UpdatePendingFlags_376820, (void* slot)) /* clears what was asked of it */
NOTHING(func_0037C720, (void* voice))            /* goes on with an effect that CRI's library plays */

/* Objects, by the kinds that have each one's code */
OBJECT(ObjFactory_create103)                      /* 0x103 */
OBJECT(ObjFactory_create27A)                      /* 0x27A */
OBJECT(ObjFactory_create212)                      /* 0x212 */
OBJECT(ObjFactory_create253)                      /* 0x253 */
OBJECT(ObjFactory_create257)                      /* 0x257, 0x259 */
OBJECT(AllocZeroedAndInit_3130E0)                 /* 0x200, 0x201, 0x202 and so on */
OBJECT(ObjFactory_create27F)                      /* 0x27F */
OBJECT(AllocAndInitObjVtable_313510)              /* 0x230 */
OBJECT(AllocAndSetupObj_313580)                   /* 0x231, 0x232 */
OBJECT(AllocZeroedAndInitVtable_3135F0)           /* 0x263 */
OBJECT(AllocZeroedAndSetupObj_313660)             /* 0x266 */
OBJECT(AllocAndInitObjVtableFull_3136D0)          /* 0x26B */
OBJECT(ForwardInitBuffer_313740)                  /* 0x26C */
OBJECT(ForwardInitVtable214Buffer_3137B0)         /* 0x23F */
OBJECT(ForwardInitBuffer_313890)                  /* 0x2A5 */
OBJECT(ForwardInitObj28B0Buffer_313900)           /* 0x2A6 */
OBJECT(ForwardInitBuffer_313820)                  /* 0x2A2, 0x2A3, 0x2A4 and so on */
OBJECT(ForwardSetupBuffer_28E018_313970)          /* 0x2AD */
OBJECT(ForwardInitBuffer_313A60)                  /* 0x300 */
OBJECT(ForwardInitBuffer_313AD0)                  /* 0x301 */
OBJECT(ForwardInitBuffer_313B40)                  /* 0x302 */
OBJECT(ForwardInitBuffer_313BB0)                  /* 0x303 */
OBJECT(ForwardInitBuffer_313C20)                  /* 0x304 */
OBJECT(ForwardInitBuffer_313C90)                  /* 0x305 */
OBJECT(ForwardInitBuffer_313D00)                  /* 0x306 */
OBJECT(ForwardInitBuffer_313D70)                  /* 0x307 */
OBJECT(ForwardInitBuffer_313DE0)                  /* 0x308 */
OBJECT(AllocZeroedBlock_313E50)                   /* 0x309 */
OBJECT(ForwardInitBuffer_313EC0)                  /* 0x30A */
OBJECT(ForwardInitBuffer_313F30)                  /* 0x30B */
OBJECT(ForwardInitBuffer_313FA0)                  /* 0x30C */
OBJECT(ForwardInitBuffer_314010)                  /* 0x30D */
OBJECT(ForwardInitBuffer_314080)                  /* 0x30E */
OBJECT(ForwardInitBuffer_3140F0)                  /* 0x30F */
OBJECT(ForwardInitBuffer_314160)                  /* 0x310 */
OBJECT(ForwardInitBuffer_3141D0)                  /* 0x311 */
OBJECT(ForwardInitBuffer_314240)                  /* 0x312 */
OBJECT(ForwardInitBuffer_3142B0)                  /* 0x313 */
OBJECT(ForwardInitBuffer_314320)                  /* 0x314 */
OBJECT(ForwardInitBuffer_314400)                  /* 0x317 */
OBJECT(ForwardInitBuffer_314470)                  /* 0x318 */
OBJECT(ForwardInitBuffer_3144E0)                  /* 0x319 */
OBJECT(ForwardInitBuffer_314550)                  /* 0x31A */
OBJECT(ForwardInitBuffer_3145C0)                  /* 0x31B */
OBJECT(ForwardInitBuffer_314630)                  /* 0x31C */
OBJECT(ForwardInitBuffer_3146A0)                  /* 0x31D */
OBJECT(ForwardInitBuffer_314710)                  /* 0x31E */
OBJECT(ForwardInitBuffer_314780)                  /* 0x31F */
OBJECT(ForwardInitBuffer_3147F0)                  /* 0x320 */
OBJECT(AllocZeroAndInit_9E0_314860)               /* 0x322 */
OBJECT(ForwardInitBuffer_3148D0)                  /* 0x323 */
OBJECT(ForwardInitBuffer_314940)                  /* 0x324 */
OBJECT(ForwardInitBuffer_3149B0)                  /* 0x325 */
OBJECT(ForwardInitBuffer_314A20)                  /* 0x326 */
OBJECT(ForwardInitBuffer_314A90)                  /* 0x327 */
OBJECT(ForwardInitBuffer_314B00)                  /* 0x328 */
OBJECT(ForwardInitBuffer_314B70)                  /* 0x329 */
OBJECT(ForwardInitBuffer_314BE0)                  /* 0x32A */
OBJECT(ForwardInitBuffer_314C50)                  /* 0x32B */
OBJECT(ForwardInitBuffer_314CC0)                  /* 0x32C */
OBJECT(ForwardInitBuffer_314D30)                  /* 0x32D */
OBJECT(ForwardInitBuffer_314DA0)                  /* 0x32E */
OBJECT(ForwardInitBuffer_314E10)                  /* 0x32F */
OBJECT(ForwardInitBuffer_314E80)                  /* 0x330 */
OBJECT(ForwardInitBuffer_314EF0)                  /* 0x331 */
OBJECT(ForwardInitBuffer_314F60)                  /* 0x332 */
OBJECT(ForwardInitBuffer_314FD0)                  /* 0x333 */
OBJECT(ForwardInitObjVtableBuffer_315040)         /* 0x334 */
OBJECT(ForwardSetObjVtableBuffer_3150B0)          /* 0x335 */
OBJECT(ForwardInitObjVu0Block_315120)             /* 0x336 */
OBJECT(ForwardInitVu0ObjBlock_315190)             /* 0x337 */
OBJECT(ForwardInitVu0ObjData_315200)              /* 0x338 */
OBJECT(ForwardInitObjVu0Array_315270)             /* 0x339 */
OBJECT(AllocZeroedAndInitObjSlots_3152E0)         /* 0x33A */
OBJECT(AllocZeroedAndInitObjSlots_315350)         /* 0x33B */
OBJECT(AllocZeroedAndInitObjSlots_3153C0)         /* 0x33C */
OBJECT(AllocZeroedAndInitObjSlots_315430)         /* 0x33D */
OBJECT(AllocZeroedAndInitObjSlots_3154A0)         /* 0x33E */
OBJECT(AllocZeroedAndInitObjSlots_315510)         /* 0x33F */
OBJECT(AllocZeroedAndSetupFields214And620_315580) /* 0x340 */
OBJECT(AllocZeroedAndInitVu0SlotArray4_3155F0)    /* 0x341 */
OBJECT(AllocZeroedAndInitVu0SlotArray5_315660)    /* 0x342 */
OBJECT(AllocZeroedAndInitVu0SlotArray5B_3156D0)   /* 0x343 */
OBJECT(AllocZeroedAndInitVu0SlotArray4B_315740)   /* 0x344 */
OBJECT(AllocZeroedAndInitObjSlots_3157B0)         /* 0x345 */
OBJECT(AllocZeroedAndInitObjSlotsB_315820)        /* 0x346 */
OBJECT(AllocZeroedAndForwardInit1A25A0_315890)    /* 0x347 */
OBJECT(ForwardInit1A3A98_315900)                  /* 0x348 */
OBJECT(ForwardInit1A3D10_315970)                  /* 0x349 */
OBJECT(ForwardInit1A42E8_3159E0)                  /* 0x34F */
OBJECT(ForwardInit1A5100_315A50)                  /* 0x350 */
OBJECT(ForwardInit1A5FD8_315AC0)                  /* 0x351 */
OBJECT(ForwardInit1A7788_315BA0)                  /* 0x353 */
OBJECT(ForwardInit1A8150_315C10)                  /* 0x354 */
OBJECT(ForwardInit1A8348_315C80)                  /* 0x355 */
OBJECT(ForwardInit1A86F8_315CF0)                  /* 0x356 */
OBJECT(ForwardInit1A88B0_315D60)                  /* 0x357 */
OBJECT(ForwardInit1A9688_315DD0)                  /* 0x358 */
OBJECT(ForwardInit1A9858_315E40)                  /* 0x359 */
OBJECT(ForwardInit1ABD40_315EB0)                  /* 0x35A */
OBJECT(ForwardInit1ADB88_315F20)                  /* 0x35C */
OBJECT(ForwardInit1AE798_315F90)                  /* 0x35D */
OBJECT(ForwardInit1B0290_316000)                  /* 0x35E */
OBJECT(ForwardInit1B0B70_316070)                  /* 0x35F */
OBJECT(ForwardInit1B0CE8_3160E0)                  /* 0x360, 0x364 */
OBJECT(ForwardInitObject_3161C0)                  /* 0x371 */
OBJECT(ForwardInitObject_316230)                  /* 0x381 */
OBJECT(ForwardInit1C9140_316150)                  /* 0x390, 0x361, 0x362 and so on */
OBJECT(ForwardInit1A6D68_315B30)                  /* 0x352, 0x3A6, 0x3A7 */
OBJECT(ForwardInitObject_3162A0)                  /* 0x3B0 */
OBJECT(ForwardInitObject_316310)                  /* 0x3B2 */
OBJECT(ForwardInitObject_316380)                  /* 0x3B3 */
OBJECT(ForwardInitObject_3163F0)                  /* 0x3B5 */
OBJECT(ForwardInitObject_316460)                  /* 0x3B6 */
OBJECT(ForwardInitObject_3164D0)                  /* 0x3BB */
OBJECT(ForwardInitObject_3165B0)                  /* 0x3BD */
OBJECT(ForwardInitObject_316620)                  /* 0x3BE */
OBJECT(ForwardInitObject_316690)                  /* 0x3BF */
OBJECT(ForwardInitObject_316700)                  /* 0x3E4, 0x3E5, 0x3E6 and so on */
OBJECT(ForwardInitObject_316770)                  /* 0x3E9 */
OBJECT(ForwardInitObject_3167E0)                  /* 0x3EA */
OBJECT(ForwardInitObject_316850)                  /* 0x3EB */
OBJECT(ForwardInitObject_316540)                  /* 0x3BC, 0x3C0, 0x3C1 and so on */
OBJECT(ForwardInitObject_3168C0)                  /* 0x400 */
OBJECT(ForwardInitObject_316930)                  /* 0x401 */
OBJECT(ForwardInitObject_3169A0)                  /* 0x402 */
OBJECT(ForwardInitObject_316A10)                  /* 0x403 */
OBJECT(AllocZeroedAndForward_316A80)              /* 0x404 */
OBJECT(AllocZeroedAndForward_316AF0)              /* 0x405 */
OBJECT(AllocZeroedAndForward_316B60)              /* 0x406 */
OBJECT(AllocZeroedAndForward_316BD0)              /* 0x407 */
OBJECT(AllocZeroedAndForward_316C40)              /* 0x408 */
OBJECT(AllocZeroedAndForward_316CB0)              /* 0x409 */
OBJECT(AllocZeroedAndForward_316D20)              /* 0x40A */
OBJECT(AllocZeroedAndForward_316D90)              /* 0x40C */
OBJECT(AllocZeroedAndForward_316E00)              /* 0x40D */
OBJECT(AllocZeroedAndForward_316E70)              /* 0x40E */
OBJECT(AllocZeroedAndForward_316EE0)              /* 0x410 */
OBJECT(AllocZeroedAndForward_316F50)              /* 0x411 */
OBJECT(AllocZeroedAndForward_316FC0)              /* 0x412 */
OBJECT(AllocZeroedAndForward_317030)              /* 0x413 */
OBJECT(AllocZeroedAndForward_3170A0)              /* 0x414 */
OBJECT(AllocZeroedAndForward_317110)              /* 0x415 */
OBJECT(AllocZeroedAndForward_317180)              /* 0x416 */
OBJECT(AllocZeroedAndForward_3171F0)              /* 0x417 */
OBJECT(AllocZeroedAndForward_317260)              /* 0x418 */
OBJECT(AllocZeroedAndForward_3172D0)              /* 0x419 */
OBJECT(AllocZeroedAndForwardInit179D58_317340)    /* 0x41A */
OBJECT(AllocAndInit8E0_3173B0)                    /* 0x41B */
OBJECT(AllocAndInit1DB0_317420)                   /* 0x41C */
OBJECT(Setup_0x780_17C4A8_317490)                 /* 0x41D */
OBJECT(AllocAndInit8A0_317500)                    /* 0x41F */
OBJECT(AllocAndInit6B0_317570)                    /* 0x420 */
OBJECT(AllocAndInit680_3175E0)                    /* 0x421 */
OBJECT(AllocInitObj17E0F8_317650)                 /* 0x422 */
OBJECT(AllocInitObj17E828_3176C0)                 /* 0x423 */
OBJECT(AllocInitObj17EA98_317730)                 /* 0x424 */
OBJECT(AllocInitObj17EC08_3177A0)                 /* 0x425 */
OBJECT(AllocInitObj17EE40_317810)                 /* 0x426 */
OBJECT(AllocInitObj17F270_317880)                 /* 0x428 */
OBJECT(AllocInitObj17F4E0_3178F0)                 /* 0x429 */
OBJECT(AllocInitObj17FB48_317960)                 /* 0x42B */
OBJECT(AllocInitObj1808E8_3179D0)                 /* 0x42C */
OBJECT(AllocInitObj181638_317A40)                 /* 0x42D */
OBJECT(AllocInitObj181838_317AB0)                 /* 0x42E */
OBJECT(AllocInitObj1825E0_317B20)                 /* 0x42F */
OBJECT(AllocInitObj182888_317B90)                 /* 0x430 */
OBJECT(AllocInitObj183348_317C00)                 /* 0x431 */
OBJECT(AllocInitObj1835A0_317C70)                 /* 0x432 */
OBJECT(AllocInitObj183848_317CE0)                 /* 0x440 */
OBJECT(ForwardInitBuffer_314390)                  /* 0x315, 0x316, 0x321 and so on */
OBJECT(ObjFactory_create600)                      /* 0x600 */
OBJECT(CreateObjectWithVtableB)                   /* 0x1100 */
OBJECT(AllocInitObj3184E0_317F00)                 /* 0x1200 */
OBJECT(CreateObjectWithVtableC)                   /* 0xFF02 */
OBJECT(CreateObjectWithVtableA)                   /* 0x500, 0xFF01 */
