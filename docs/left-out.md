# Functions left empty

The game's code in the port calls 144 functions that the port doesn't have yet. `chain-yanker/game/outside.c` has an empty version of each. The ones that return something return 0, and `cSnd_CalcListenerPanDist` says that a sound is right in front. The program's `--list-calls` option prints the name of each when the game first calls it.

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
| `func_0031C4E0` | Makes the player |
| `pl00_DiscardWeapon` | Makes the player drop a weapon |
| `pl00_DiscardThrowObj` | Makes the player drop what can be thrown |
| `pl00_CkSubScreen` | Finds whether the player can open the menu |
| `cHeatSys_Initialize` | Empties the player's gauge |
| `func_002C8EF8` | Finds the table of the player's moves |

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
| `func_0012E670` | Finds the floor and the walls in a room's file |
| `ListOwner_updateFollowFocus` | Goes on with the floors and walls that move |
| `InitZeroAndSetup_12E800` | Forgets the floors and walls when a room ends |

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
| `ForwardListEntries_2C5470` | Moves scenery by an animation |
| `func_00307A60` | Finds the scenery that can hide the player from the camera |
| `func_00307B28` | Hides that scenery when it does |
| `func_0030F8B0` | Removes the objects that asked for it |
| `Trans_Clipmatrix_set` | Works out what the camera can see |
| `func_0031A018` | Removes a part of the scenery |
| `func_0031D2F8` | Gets a part in the background ready for its own program |
| `cModel_Trans_screen` | Draws an object at a place on the screen |
| `func_001F8AD8` | Finds whether something is in front of the camera. The answer is always yes, because a wide picture shows more than the original's |

## The bones of models

| Function | In the game |
|---|---|
| `func_001501D0` | Works out where a bone is |
| `func_00156D70` | Mixes two poses of a bone |

## Files for enemies and objects, which load while the game runs

| Function | In the game |
|---|---|
| `ResetSlotArray_1FE6C8` | Clears a list of these files |
| `cDataManager_addPinnedData` | Adds a file that stays loaded |
| `cDataManager_clear` | Frees these files when a room ends |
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
| `cSnd_CalcListenerPanDist` | Works out how far a sound is, and from where it comes |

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
