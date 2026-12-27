# Functions left empty

The game's code in the port calls 392 functions that the port doesn't have yet. `chain-yanker/game/outside.c` has an empty version of each. Most that return something return 0. The program ends, with the name, at one that needs a result that nothing can stand in for. The program's `--list-calls` option prints the name of each when the game first calls it.

This is all of them, by what they're for, with what the game's own version does. [Game code](game-code.md) describes what the port has. `python3 scripts/left_out.py --update-docs` makes this list from the comments in that file, and a test checks that it's up to date.

## The I/O processor and the modules that the game loads

The port has code of its own in place of all this, so nothing is missing.

| Function | In the game |
|---|---|
| `func_002BE028` | Restarts the I/O processor |
| `FileLoader_readWholeFile` | Reads the archive that has the modules |
| `func_002BE240` | Starts a module |
| `func_002BE4E8` | Frees the archive |
| `func_0030D1F8` | Starts the timer that measures a frame |
| `func_002BE6E8` | Clears the list of modules with code of the game |
| `func_002BE818` | Frees the module of the room |
| `SlotIds_sendSetup` | Gives the memory card's module its settings |
| `cMc_DllLoad` | Loads the memory card's module |
| `func_0` | Starts the memory card's module |
| `cMc_DllRelease` | Frees the memory card's module |

## The player

| Function | In the game |
|---|---|
| `pl00_DiscardWeapon` | Makes the player drop a weapon |
| `pl00_DiscardThrowObj` | Makes the player drop what can be thrown |
| `pl00_CkSubScreen` | Finds whether the player can open the menu |
| `func_002C8EF8` | Finds the table of the player's moves |
| `cModel_setTextureExchange` | Gives him other textures |
| `func_00100870` | Sets up how the pieces at his waist hang |
| `func_00107C68` | Moves the solids for them |
| `cPartner_moveHover` | Lets them swing |
| `KillEffect` | Ends an effect that belongs to an object |

## The startup and the main loop

The decompilation has no C for these yet.

| Function | In the game |
|---|---|
| `func_0030AC40` | The main loop, and what comes before its first frame |
| `func_001FF858` | Loads the list of files |
| `func_00201290` | Starts the next file in the queue |
| `func_0030F518` | A random number from 0 to 1 |
| `func_00377FA0` | The sound driver's random number |

## Fades

The decompilation has no C for these yet.

| Function | In the game |
|---|---|
| `func_003077B0` | Sets a fade up |
| `classFADE_start` | Starts one |
| `classFADE_kill` | Ends one |
| `classFADE_status` | How far one is |
| `func_00307388` | Draws one, and goes on to the next frame |

## Pads

The decompilation has no C for this yet.

| Function | In the game |
|---|---|
| `func_0031B560` | Turns what a pad sent into buttons and sticks |

## Movies

The decompilation has no C for these yet.

| Function | In the game |
|---|---|
| `func_002B5028` | Fills the lists of movies |
| `func_002D3C78` | Starts a movie |
| `func_002B4A50` | Goes on with every movie |

## Music

The decompilation has no C for these yet.

| Function | In the game |
|---|---|
| `func_002CAF28` | Makes sounds quieter under a menu |
| `cSnd_BgmControl` | Goes on with every piece of music |

## Sound effects

The decompilation has no C for these yet.

| Function | In the game |
|---|---|
| `cSndMemHeap_Alloc` | Takes a part of the sound processor's memory |
| `func_002CABE8` | Loads the room's bank |
| `cSndSeVoice_Setup` | Chooses the effect that plays |
| `SdeVmngOpenForIss` | Finds a voice for an effect |
| `func_003781F8` | Finds how loud an effect is from there |
| `func_00378398` | Finds its other value for a distance |

## The layouts, which show pictures such as the title's

The decompilation has no C for these yet.

| Function | In the game |
|---|---|
| `cIDBase_getIDWork` | Finds an entry by its number |
| `func_002ACF30` | Gives entries back |
| `cIDBase_transTex` | Draws an entry's picture |
| `func_002ABDC0` | Goes through the parts of an entry's texture |
| `func_002AC6E0` | Follows a curved path |
| `func_002AC878` | Follows a straight one |

## Angles

The decompilation has no C for these yet.

| Function | In the game |
|---|---|
| `capVu0Sin` | The sine of an angle |
| `capVu0Cos` | Its cosine |
| `capVu0Atan2` | The angle of a direction |
| `Adjust_theta` | Brings an angle into a half turn either way |

## Going from room to room

The decompilation has no C for these yet.

| Function | In the game |
|---|---|
| `func_002A5EC0` | Starts a room |
| `func_002A67D0` | Leaves one |
| `func_002000F8` | Waits for the dark, and then leaves the room |

## The rooms' own code

It's in modules on the disc, and the port never runs the code in them.

| Function | In the game |
|---|---|
| `func_002BE838` | Loads a module, which adds its functions to the room |

## The scenery

The decompilation has no C for these yet.

| Function | In the game |
|---|---|
| `func_0031D3D0` | Makes one part |
| `ObjTrans` | Draws every object |
| `func_001501D0` | Works out where a part of a model is |
| `func_00156D70` | Mixes two matrices |
| `MtxInverse` | Turns a matrix around |
| `Adjust_theta_vec` | Brings three angles into a half turn either way |
| `func_00155358` | Fills in the packets of a mesh |
| `func_00154A90` | The same for one that bends |
| `func_00153B00` | Sets how a mesh is drawn |
| `func_0014B810` | Queues it |
| `func_0014D0E8` | Makes the packet that goes ahead of a model's meshes |
| `func_00148690` | Chooses a mesh's textures |
| `func_00148D30` | Does that for a mesh that shines |

## The camera and the light

The decompilation has no C for these yet.

| Function | In the game |
|---|---|
| `cCamera_update` | Makes the camera's matrices |
| `LightData_Load` | Reads a room's light from its file |
| `cWorldLight_Light_curent_set` | Chooses one of the room's settings |
| `cWorldLight_Move` | Goes on with the light and the fog |

## The player's model, and what he does

The decompilation has no C for these yet.

| Function | In the game |
|---|---|
| `func_00107F58` | Makes him |
| `func_00108AB0` | Goes on with him for a frame |
| `func_0031C5C0` | Puts him at the place where the room starts |
| `cModel_setupModel` | Makes a model with bones |
| `func_00149C20` | Makes the bones |
| `cModel_Tag_set_rate` | Queues its meshes |

## The floor and the walls

The decompilation has no C for these yet.

| Function | In the game |
|---|---|
| `ChkLine` | Finds the first of them between two places |
| `func_001361A0` | Finds whether a place is inside a square |
| `func_0012F750` | Checks one of them |

## The player's motions

The decompilation has no C for these yet.

| Function | In the game |
|---|---|
| `setMotionInfo` | Starts a motion |
| `moveMotion` | Goes on with a motion, and says whether it's over |
| `func_00156508` | Reads a number of 16 bits |
| `func_00156550` | Reads three of them |
| `IK_InverseKinematics` | Bends the legs so that the feet are on the floor |

## Enemies

| Function | In the game |
|---|---|
| `cEmManage_reset` | Removes every enemy when a new game starts |
| `func_00290230` | Removes every enemy when a room starts |
| `cEmManage_Main` | Moves the enemies |
| `cEmSetParam_roomInit` | Forgets the last room's list of enemies |
| `cEmSetParam_setEmData` | Makes the enemies in a room's list |

## Hits and damage

| Function | In the game |
|---|---|
| `func_001FDEA8` | Clears the lists of hits when a new game starts |
| `func_001FDF88` | Clears the lists of hits when a room starts |
| `func_001FDFD8` | Goes on with the hits, and holds the game still for a moment after one |
| `InitPools_1FDFA8` | Clears the lists of hits when a room ends |

## Collisions

| Function | In the game |
|---|---|
| `func_002B8B50` | Sets up which kinds of objects can touch |
| `func_002B9D58` | Finds the objects that touch |
| `RecPool_dispatchUsed` | Empties the list of objects that can touch when a room ends |
| `arrayFree` | Frees that list |
| `func_00134690` | Clears the list of what can't be walked through |
| `func_00130700` | Finds the solid objects on a line |
| `ListOwner_updateFollowFocus` | Goes on with the floors and walls that move |

## Finding a way through a room

| Function | In the game |
|---|---|
| `func_002A6C78` | Clears the list of who is looking for a way |
| `func_002A6FF8` | Goes on looking for a way |
| `func_0031BE78` | Forgets the last room's map of ways |
| `func_0031C1D0` | Takes the map of ways in a room's file |

## A room's objects and scenery

| Function | In the game |
|---|---|
| `func_002A71B0` | Finds one of the tables in a room's file |
| `cOmSetParam_setOmData` | Makes the objects in a room's list |
| `func_00307A60` | Finds the scenery that can hide the player from the camera |
| `func_00307B28` | Hides that scenery when it does |
| `func_0030F8B0` | Removes the objects that asked for it |
| `Trans_Clipmatrix_set` | Works out what the camera can see |
| `func_0031A018` | Removes a part of the scenery |
| `func_0031D2F8` | Gets a part in the background ready for its own program |
| `cModel_Trans_screen` | Draws an object at a place on the screen |
| `func_001F8AD8` | Finds whether something is in front of the camera |

## Files for enemies and objects, which load while the game runs

| Function | In the game |
|---|---|
| `func_001FE748` | Goes on loading these files |

## Cameras and light

| Function | In the game |
|---|---|
| `cAreaCamManager_SetData` | Takes the camera's places in a room's file |
| `cAreaCamManager_easeCamera` | Moves the camera nearer or further by where the player is |
| `cCamera_stepState` | Moves the camera with the player |

## Effects such as dust and sparks

| Function | In the game |
|---|---|
| `func_00150C10` | Takes a file of textures |
| `func_001509A0` | Makes packets for the graphics chip |
| `InitEspWork` | Clears the list of effects |
| `InitEmitterWork` | Clears the list of what makes effects |
| `func_00305A68` | Clears both lists and takes the data for a room |
| `func_00305B90` | Removes the effects when a room ends |
| `MoveEffect` | Moves the effects |
| `TransEsp` | Draws the effects |

## Events, doors and what a place in a room does

| Function | In the game |
|---|---|
| `ResetObjectState_2962B0` | Clears the event |
| `func_00296530` | Goes on with the event |
| `func_00296350` | Ends the event when a room ends |
| `cScenario_moveFrame` | Calls what an event does before the rest of the frame |
| `cScenario_checkEnd` | Ends the level when that was asked for |
| `cScenario_endMess` | Ends the messages when the player dies |
| `func_002C0F90` | Takes the list of these places in a room's file |
| `func_002C1618` | Finds the place that the player is at |
| `SlotOwner_freeSlots` | Frees what these places had |
| `cActionButton_resetEntries` | Forgets what the action button could do |

## What's on the screen during a level: the gauges and counters

| Function | In the game |
|---|---|
| `DispMgr_reset` | Clears all of it when a new game starts |
| `cHookList_callAll` | Clears all of it when a room starts |
| `cPlayer_resetWorkRecords` | Clears a part of it when a room ends |
| `func_00140E58` | Goes on with all of it |
| `func_001410A8` | Draws all of it |

## Menus, the options among them

| Function | In the game |
|---|---|
| `cMenu_loadDataTables` | Finds the tables for messages and menus |
| `func_0015FD98` | Sets up the menus |
| `func_0015FEE0` | Closes every menu when a room starts |
| `cSubScr_SubScrOn` | Opens a menu |
| `func_001601D8` | Goes on with the open menu |
| `func_00160B90` | Draws the open menu |
| `Tramp_func_0015FF10_001612A8_1612A8` | Closes the menus when a room ends |

## Loading, saving and checkpoints

| Function | In the game |
|---|---|
| `cCoreSave_gameInit` | Sets the player's progress for a new game |
| `cCoreSave_spawnItems` | Puts back the items that were left in a room |
| `func_002BF130` | Sets up the screen for loading and saving |
| `func_002BF150` | Closes that screen when a room starts |
| `cSaveLoad_openLoad` | Opens that screen to load a game |
| `func_002BF2D0` | Goes on with that screen |
| `WorkArea_clear` | Clears the checkpoint |
| `func_002BF8F8` | Sets the checkpoint at the start of a room |
| `func_002BF948` | Goes back to the checkpoint when the player continues |
| `func_002C0038` | Takes the progress back from the checkpoint in some rooms |
| `func_002BEBC8` | Chooses the part of the progress that is about a room |

## Fonts, messages and text

| Function | In the game |
|---|---|
| `func_002A4970` | Sets up the font |
| `cFont_setMessageTextures` | Takes the textures for a room's messages |
| `cFont_setTextureAddr` | Takes the textures of a font |
| `func_00299348` | Clears the texts |
| `func_002993A0` | Finds a room's texts |
| `func_00299860` | Does nothing either |
| `cMessage_initWinList` | Clears the messages |
| `cMessage_create` | Opens a message |
| `cMessage_updateAll` | Goes on with the messages |
| `func_002AF028` | Draws the messages |
| `cMessDrawFont_setEnvInit` | Sets how a text is drawn |
| `func_002AF6A8` | Sets where a text is drawn |
| `cIDBase_transText` | Draws a layout's text |

## Parts of a layout that aren't pictures

The title screen's has none.

| Function | In the game |
|---|---|
| `cIDBase_transSprite` | Draws a set of sprites |
| `cIDBase_transIcon` | Draws an icon |
| `cIDBase_transPanel` | Draws a window |

## What covers the game: the picture while it loads, and a message

| Function | In the game |
|---|---|
| `Obj0000_Clear_Bytes_D_003C2554_D_003C2555_2B6598` | Says that no picture is shown |
| `cNowLoading_executeTask` | Shows the picture while a room loads |
| `cNowLoading_exitTask` | Ends that picture |
| `func_002A6DA8` | Shows a message while no pad is connected |

## Sounds at a place in a room

| Function | In the game |
|---|---|
| `InitSubsystemGroup_2CA518` | Moves the listener with the camera, and goes on with the places that have sounds |
| `func_00308DA8` | Finds whether something is in the way of a sound |
| `cSndSeVoice_ckHitSet` | Finds whether a place has a sound of its own |

## Sound effects that CRI's library plays, and reverb

| Function | In the game |
|---|---|
| `cSeData_PrepareDecode` | Loads a bank's effects of this kind |
| `cSnd_loadSoundGroup` | Sets the reverb of a room |

## Music that's in memory, or that depends on the place or the fight

| Function | In the game |
|---|---|
| `cSnd_BgmStageChange` | Fades out the last room's music |
| `func_002D0EA0` | Changes the music with the place and the fight |
| `cSndBgmNode_Fade` | Goes on with such a change |
| `func_002CCD80` | Sets the volume of each track by the fight |
| `cSnd_GetBgmLinkPtr` | Finds an entry in one of the lists behind the table of music |
| `cSnd_GetBgmEntryPtr` | Finds an entry in another of those lists |
| `func_0032BDC0` | Plays music from memory |

## Music with several tracks that play together: CRI's AIX

The first two would start it, so no node ever has one, and the others are never called with one.

| Function | In the game |
|---|---|
| `func_00374360` | Plays it from a file |
| `func_00374508` | Plays it from memory |
| `ClearSequenceNode_374318` | Clears it |
| `func_00374548` | Stops it |
| `func_00374570` | Pauses it |
| `func_00374598` | Goes on |
| `func_003745C0` | Sets a track's volume |
| `func_00374720` | Fades a track |
| `func_003748A8` | Whether it's over |

## For the game's developers

| Function | In the game |
|---|---|
| `func_003A6A20` | Prints to their computer |
| `ClearWordPair_201AD0` | Starts the demo for a trade show |
| `cE3_exec` | Runs it |

## Sequences of notes, and sounds that are streamed from the disc

Nothing in the port starts one.

| Function | In the game |
|---|---|
| `rexeCmdExec` | Follows a request for a sound that's playing |
| `rexeCtlOpen` | Starts a sound from the disc |
| `BuildSlotEntry_376200` | Follows a request for a sequence that's playing |
| `SndSlot_startFromDesc` | Starts a sequence |
| `ClearInvalidEntry_376400` | Ends one that has nothing left |
| `ssqCtlPodMain` | Goes on with one |
| `ssqCtlTrkControl` | Goes on with its tracks |
| `UpdateSlotState_3767B0` | Works out whether it's over |
| `UpdatePendingFlags_376820` | Clears what was asked of it |
| `func_0037C720` | Goes on with an effect that CRI's library plays |

## Objects, by the kinds that have each one's code

| Function | In the game |
|---|---|
| `ObjFactory_create103` | 0x103 |
| `ObjFactory_create27A` | 0x27A |
| `ObjFactory_create212` | 0x212 |
| `ObjFactory_create253` | 0x253 |
| `ObjFactory_create257` | 0x257, 0x259 |
| `AllocZeroedAndInit_3130E0` | 0x200, 0x201, 0x202 and so on |
| `ObjFactory_create27F` | 0x27F |
| `AllocAndInitObjVtable_313510` | 0x230 |
| `AllocAndSetupObj_313580` | 0x231, 0x232 |
| `AllocZeroedAndInitVtable_3135F0` | 0x263 |
| `AllocZeroedAndSetupObj_313660` | 0x266 |
| `AllocAndInitObjVtableFull_3136D0` | 0x26B |
| `ForwardInitBuffer_313740` | 0x26C |
| `ForwardInitVtable214Buffer_3137B0` | 0x23F |
| `ForwardInitBuffer_313890` | 0x2A5 |
| `ForwardInitObj28B0Buffer_313900` | 0x2A6 |
| `ForwardInitBuffer_313820` | 0x2A2, 0x2A3, 0x2A4 and so on |
| `ForwardSetupBuffer_28E018_313970` | 0x2AD |
| `ForwardInitBuffer_313A60` | 0x300 |
| `ForwardInitBuffer_313AD0` | 0x301 |
| `ForwardInitBuffer_313B40` | 0x302 |
| `ForwardInitBuffer_313BB0` | 0x303 |
| `ForwardInitBuffer_313C20` | 0x304 |
| `ForwardInitBuffer_313C90` | 0x305 |
| `ForwardInitBuffer_313D00` | 0x306 |
| `ForwardInitBuffer_313D70` | 0x307 |
| `ForwardInitBuffer_313DE0` | 0x308 |
| `AllocZeroedBlock_313E50` | 0x309 |
| `ForwardInitBuffer_313EC0` | 0x30A |
| `ForwardInitBuffer_313F30` | 0x30B |
| `ForwardInitBuffer_313FA0` | 0x30C |
| `ForwardInitBuffer_314010` | 0x30D |
| `ForwardInitBuffer_314080` | 0x30E |
| `ForwardInitBuffer_3140F0` | 0x30F |
| `ForwardInitBuffer_314160` | 0x310 |
| `ForwardInitBuffer_3141D0` | 0x311 |
| `ForwardInitBuffer_314240` | 0x312 |
| `ForwardInitBuffer_3142B0` | 0x313 |
| `ForwardInitBuffer_314320` | 0x314 |
| `ForwardInitBuffer_314400` | 0x317 |
| `ForwardInitBuffer_314470` | 0x318 |
| `ForwardInitBuffer_3144E0` | 0x319 |
| `ForwardInitBuffer_314550` | 0x31A |
| `ForwardInitBuffer_3145C0` | 0x31B |
| `ForwardInitBuffer_314630` | 0x31C |
| `ForwardInitBuffer_3146A0` | 0x31D |
| `ForwardInitBuffer_314710` | 0x31E |
| `ForwardInitBuffer_314780` | 0x31F |
| `ForwardInitBuffer_3147F0` | 0x320 |
| `AllocZeroAndInit_9E0_314860` | 0x322 |
| `ForwardInitBuffer_3148D0` | 0x323 |
| `ForwardInitBuffer_314940` | 0x324 |
| `ForwardInitBuffer_3149B0` | 0x325 |
| `ForwardInitBuffer_314A20` | 0x326 |
| `ForwardInitBuffer_314A90` | 0x327 |
| `ForwardInitBuffer_314B00` | 0x328 |
| `ForwardInitBuffer_314B70` | 0x329 |
| `ForwardInitBuffer_314BE0` | 0x32A |
| `ForwardInitBuffer_314C50` | 0x32B |
| `ForwardInitBuffer_314CC0` | 0x32C |
| `ForwardInitBuffer_314D30` | 0x32D |
| `ForwardInitBuffer_314DA0` | 0x32E |
| `ForwardInitBuffer_314E10` | 0x32F |
| `ForwardInitBuffer_314E80` | 0x330 |
| `ForwardInitBuffer_314EF0` | 0x331 |
| `ForwardInitBuffer_314F60` | 0x332 |
| `ForwardInitBuffer_314FD0` | 0x333 |
| `ForwardInitObjVtableBuffer_315040` | 0x334 |
| `ForwardSetObjVtableBuffer_3150B0` | 0x335 |
| `ForwardInitObjVu0Block_315120` | 0x336 |
| `ForwardInitVu0ObjBlock_315190` | 0x337 |
| `ForwardInitVu0ObjData_315200` | 0x338 |
| `ForwardInitObjVu0Array_315270` | 0x339 |
| `AllocZeroedAndInitObjSlots_3152E0` | 0x33A |
| `AllocZeroedAndInitObjSlots_315350` | 0x33B |
| `AllocZeroedAndInitObjSlots_3153C0` | 0x33C |
| `AllocZeroedAndInitObjSlots_315430` | 0x33D |
| `AllocZeroedAndInitObjSlots_3154A0` | 0x33E |
| `AllocZeroedAndInitObjSlots_315510` | 0x33F |
| `AllocZeroedAndSetupFields214And620_315580` | 0x340 |
| `AllocZeroedAndInitVu0SlotArray4_3155F0` | 0x341 |
| `AllocZeroedAndInitVu0SlotArray5_315660` | 0x342 |
| `AllocZeroedAndInitVu0SlotArray5B_3156D0` | 0x343 |
| `AllocZeroedAndInitVu0SlotArray4B_315740` | 0x344 |
| `AllocZeroedAndInitObjSlots_3157B0` | 0x345 |
| `AllocZeroedAndInitObjSlotsB_315820` | 0x346 |
| `AllocZeroedAndForwardInit1A25A0_315890` | 0x347 |
| `ForwardInit1A3A98_315900` | 0x348 |
| `ForwardInit1A3D10_315970` | 0x349 |
| `ForwardInit1A42E8_3159E0` | 0x34F |
| `ForwardInit1A5100_315A50` | 0x350 |
| `ForwardInit1A5FD8_315AC0` | 0x351 |
| `ForwardInit1A7788_315BA0` | 0x353 |
| `ForwardInit1A8150_315C10` | 0x354 |
| `ForwardInit1A8348_315C80` | 0x355 |
| `ForwardInit1A86F8_315CF0` | 0x356 |
| `ForwardInit1A88B0_315D60` | 0x357 |
| `ForwardInit1A9688_315DD0` | 0x358 |
| `ForwardInit1A9858_315E40` | 0x359 |
| `ForwardInit1ABD40_315EB0` | 0x35A |
| `ForwardInit1ADB88_315F20` | 0x35C |
| `ForwardInit1AE798_315F90` | 0x35D |
| `ForwardInit1B0290_316000` | 0x35E |
| `ForwardInit1B0B70_316070` | 0x35F |
| `ForwardInit1B0CE8_3160E0` | 0x360, 0x364 |
| `ForwardInitObject_3161C0` | 0x371 |
| `ForwardInitObject_316230` | 0x381 |
| `ForwardInit1C9140_316150` | 0x390, 0x361, 0x362 and so on |
| `ForwardInit1A6D68_315B30` | 0x352, 0x3A6, 0x3A7 |
| `ForwardInitObject_3162A0` | 0x3B0 |
| `ForwardInitObject_316310` | 0x3B2 |
| `ForwardInitObject_316380` | 0x3B3 |
| `ForwardInitObject_3163F0` | 0x3B5 |
| `ForwardInitObject_316460` | 0x3B6 |
| `ForwardInitObject_3164D0` | 0x3BB |
| `ForwardInitObject_3165B0` | 0x3BD |
| `ForwardInitObject_316620` | 0x3BE |
| `ForwardInitObject_316690` | 0x3BF |
| `ForwardInitObject_316700` | 0x3E4, 0x3E5, 0x3E6 and so on |
| `ForwardInitObject_316770` | 0x3E9 |
| `ForwardInitObject_3167E0` | 0x3EA |
| `ForwardInitObject_316850` | 0x3EB |
| `ForwardInitObject_316540` | 0x3BC, 0x3C0, 0x3C1 and so on |
| `ForwardInitObject_3168C0` | 0x400 |
| `ForwardInitObject_316930` | 0x401 |
| `ForwardInitObject_3169A0` | 0x402 |
| `ForwardInitObject_316A10` | 0x403 |
| `AllocZeroedAndForward_316A80` | 0x404 |
| `AllocZeroedAndForward_316AF0` | 0x405 |
| `AllocZeroedAndForward_316B60` | 0x406 |
| `AllocZeroedAndForward_316BD0` | 0x407 |
| `AllocZeroedAndForward_316C40` | 0x408 |
| `AllocZeroedAndForward_316CB0` | 0x409 |
| `AllocZeroedAndForward_316D20` | 0x40A |
| `AllocZeroedAndForward_316D90` | 0x40C |
| `AllocZeroedAndForward_316E00` | 0x40D |
| `AllocZeroedAndForward_316E70` | 0x40E |
| `AllocZeroedAndForward_316EE0` | 0x410 |
| `AllocZeroedAndForward_316F50` | 0x411 |
| `AllocZeroedAndForward_316FC0` | 0x412 |
| `AllocZeroedAndForward_317030` | 0x413 |
| `AllocZeroedAndForward_3170A0` | 0x414 |
| `AllocZeroedAndForward_317110` | 0x415 |
| `AllocZeroedAndForward_317180` | 0x416 |
| `AllocZeroedAndForward_3171F0` | 0x417 |
| `AllocZeroedAndForward_317260` | 0x418 |
| `AllocZeroedAndForward_3172D0` | 0x419 |
| `AllocZeroedAndForwardInit179D58_317340` | 0x41A |
| `AllocAndInit8E0_3173B0` | 0x41B |
| `AllocAndInit1DB0_317420` | 0x41C |
| `Setup_0x780_17C4A8_317490` | 0x41D |
| `AllocAndInit8A0_317500` | 0x41F |
| `AllocAndInit6B0_317570` | 0x420 |
| `AllocAndInit680_3175E0` | 0x421 |
| `AllocInitObj17E0F8_317650` | 0x422 |
| `AllocInitObj17E828_3176C0` | 0x423 |
| `AllocInitObj17EA98_317730` | 0x424 |
| `AllocInitObj17EC08_3177A0` | 0x425 |
| `AllocInitObj17EE40_317810` | 0x426 |
| `AllocInitObj17F270_317880` | 0x428 |
| `AllocInitObj17F4E0_3178F0` | 0x429 |
| `AllocInitObj17FB48_317960` | 0x42B |
| `AllocInitObj1808E8_3179D0` | 0x42C |
| `AllocInitObj181638_317A40` | 0x42D |
| `AllocInitObj181838_317AB0` | 0x42E |
| `AllocInitObj1825E0_317B20` | 0x42F |
| `AllocInitObj182888_317B90` | 0x430 |
| `AllocInitObj183348_317C00` | 0x431 |
| `AllocInitObj1835A0_317C70` | 0x432 |
| `AllocInitObj183848_317CE0` | 0x440 |
| `ForwardInitBuffer_314390` | 0x315, 0x316, 0x321 and so on |
| `ObjFactory_create600` | 0x600 |
| `CreateObjectWithVtableB` | 0x1100 |
| `AllocInitObj3184E0_317F00` | 0x1200 |
| `CreateObjectWithVtableC` | 0xFF02 |
| `CreateObjectWithVtableA` | 0x500, 0xFF01 |
