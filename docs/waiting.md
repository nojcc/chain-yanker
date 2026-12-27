# What the port waits for

All of the game's code in the port comes from functions that the [decompilation](https://github.com/LucasPicoli/god-hand-decomp) has matching C for. It doesn't have C yet for 93 functions, 79,908 bytes, that the parts of the game below need. A part also needs what it names in its first line. These are the functions that are known to be missing: a part can turn out to need more, because the game calls many functions through tables.

[Functions left empty](left-out.md) lists what the port's code calls and doesn't have, for whatever reason. `python3 scripts/waiting.py --update-docs` makes this list from `chain-yanker/waiting.txt`. A test checks it, and fails once the decompilation has one of these functions.

## Starting

10 functions, 7,640 bytes.

| Function | Bytes | What it does |
|---|---:|---|
| `func_0030AC40` | 1,104 | The main loop |
| `func_001FF858` | 348 | Loads the list of files |
| `func_00201290` | 1,156 | Starts the next file in the queue |
| `func_0030F518` | 52 | A random number from 0 to 1 |
| `func_00377FA0` | 88 | The sound driver's random number, which it takes in each frame |
| `cSndMemHeap_Alloc` | 180 | A part of the sound processor's memory, for the effects that are always loaded |
| `func_002B5028` | 2,748 | Fills the lists of movies |
| `func_0031B560` | 1,444 | Turns what a pad sent into buttons and sticks |
| `capVu0Atan2` | 436 | The angle of a direction |
| `Adjust_theta` | 84 | An angle brought into a half turn either way |

## The first movie

3 functions, 1,744 bytes. It also needs: Starting.

| Function | Bytes | What it does |
|---|---:|---|
| `func_002D3C78` | 268 | Sets a movie up |
| `func_002B4A50` | 368 | Goes on with every movie |
| `func_002D3750` | 1,108 | Goes on with one |

## Restarting with the buttons

2 functions, 812 bytes. It also needs: Starting.

| Function | Bytes | What it does |
|---|---:|---|
| `func_0030B090` | 184 | Asks for a restart |
| `func_0030B420` | 628 | Stops everything for one |

## Fades

8 functions, 1,676 bytes. It also needs: Starting.

| Function | Bytes | What it does |
|---|---:|---|
| `func_003077B0` | 52 | Sets a fade up |
| `func_003077E8` | 88 | A part of the class that the rest doesn't call |
| `func_00307878` | 100 | Another |
| `func_00307388` | 856 | Draws a fade, and goes on to the next frame |
| `classFADE_start` | 380 | Starts one |
| `classFADE_kill` | 56 | Ends one |
| `classFADE_status` | 68 | How far one is |
| `classFADE_setOt` | 76 | Where it's drawn |

## Rooms

4 functions, 4,864 bytes. It also needs: Starting; The first movie.

| Function | Bytes | What it does |
|---|---:|---|
| `func_002A5EC0` | 2,000 | Starts a room |
| `func_002A67D0` | 1,096 | Leaves one |
| `func_002000F8` | 972 | Clears what a room has set |
| `LightData_Load` | 796 | A room's lights, which every room loads |

## Music

2 functions, 708 bytes. It also needs: Rooms.

| Function | Bytes | What it does |
|---|---:|---|
| `func_002CAF28` | 324 | Makes sounds quieter under a menu |
| `cSnd_BgmControl` | 384 | Goes on with every piece |

## Sound effects

5 functions, 2,708 bytes. It also needs: Rooms.

| Function | Bytes | What it does |
|---|---:|---|
| `func_002CABE8` | 552 | Loads a room's bank |
| `cSndSeVoice_Setup` | 972 | Chooses the effect that plays |
| `SdeVmngOpenForIss` | 352 | Finds a voice for it |
| `func_003781F8` | 416 | How loud it is at a distance |
| `func_00378398` | 416 | Its other value for a distance |

## The title screen, besides its own module

8 functions, 2,256 bytes. It also needs: Rooms; Fades; Music; Sound effects.

| Function | Bytes | What it does |
|---|---:|---|
| `cIDBase_getIDWork` | 112 | Finds a picture of a layout |
| `func_002ACF30` | 120 | Draws a layout's pictures |
| `cIDBase_transTex` | 256 | Draws one of them |
| `func_002ABDC0` | 648 | Moves them |
| `func_002AC6E0` | 404 | A step of their animations |
| `func_002AC878` | 320 | Another step |
| `capVu0Sin` | 196 | The sine of an angle |
| `capVu0Cos` | 200 | Its cosine |

## A room's scenery

23 functions, 20,616 bytes. It also needs: Rooms.

| Function | Bytes | What it does |
|---|---:|---|
| `cCamera_update` | 1,072 | Moves the camera |
| `func_001501D0` | 488 | Where a part of a model is |
| `func_00156D70` | 1,032 | Mixes two matrices |
| `MtxInverse` | 356 | The inverse of a matrix |
| `cWorldLight_Light_curent_set` | 1,032 | Chooses the lights |
| `cWorldLight_Move` | 2,288 | Moves them |
| `Adjust_theta_vec` | 84 | Brings three angles into a half turn |
| `func_0031D3D0` | 644 | Makes a model |
| `func_00319970` | 844 | Makes a piece of scenery |
| `func_00318B58` | 2,500 | Moves one |
| `func_0031A6B0` | 104 | How far something is from the camera |
| `cModel_Trans` | 1,316 | Draws a model |
| `ObjTrans` | 608 | Draws a room's objects |
| `func_001F8AD8` | 788 | Whether something is in front of the camera |
| `func_0014D0E8` | 1,556 | The packet ahead of a model's meshes |
| `func_00153B00` | 1,856 | How a mesh is drawn |
| `func_0014B810` | 264 | Queues a mesh |
| `func_00154A90` | 780 | The packets of a mesh that bends |
| `func_00155358` | 796 | The packets of any other |
| `func_00148690` | 1,352 | A mesh's textures |
| `func_00148D30` | 460 | The same for one that shines |
| `capVu0Sin` | 196 | The sine of an angle |
| `capVu0Cos` | 200 | Its cosine |

## A room's floor and walls

5 functions, 3,600 bytes. It also needs: A room's scenery.

| Function | Bytes | What it does |
|---|---:|---|
| `ChkLine` | 964 | The first one between two places |
| `func_0012F750` | 1,228 | Checks one of them |
| `func_00136458` | 348 | Where a line goes through a triangle |
| `func_00136030` | 368 | Whether a place is inside a triangle |
| `func_001361A0` | 692 | Whether it's inside a square |

## Gene standing in a room

25 functions, 33,680 bytes. It also needs: A room's floor and walls.

| Function | Bytes | What it does |
|---|---:|---|
| `cModel_setupModel` | 920 | Makes a model with bones |
| `func_00149C20` | 576 | Makes the bones |
| `func_0014BFE0` | 836 | Lists them |
| `func_0014C328` | 628 | The same, for another kind of model |
| `cModel_Tag_set_rate` | 2,012 | Queues the meshes |
| `func_0014D828` | 1,964 | The lights that shine on a model |
| `func_0014DFD8` | 1,264 | What one of them does |
| `func_00107F58` | 2,904 | Makes Gene |
| `func_00108AB0` | 3,700 | Goes on with him for a frame |
| `func_0031C5C0` | 540 | Puts him where the room starts |
| `setMotionInfo` | 1,704 | Starts a motion |
| `moveMotion` | 1,404 | Goes on with one |
| `Motion_seq_ctr` | 2,804 | Goes through its frames |
| `func_00158328` | 2,464 | Puts the bones where a motion has them |
| `func_00158198` | 240 | Puts them where the model's file has them |
| `func_00158CD0` | 740 | The value of a curve in bytes |
| `func_00158FC8` | 564 | The value of a curve in shorts |
| `func_00159AD0` | 716 | The same for a frame soon after the last one |
| `func_00156508` | 68 | Reads a number of 16 bits |
| `func_00156550` | 80 | Reads three of them |
| `func_00152448` | 1,496 | Finds the legs |
| `IK_InverseKinematics` | 1,848 | Places them on the floor |
| `func_00153158` | 1,712 | Bends them |
| `func_00147C88` | 1,240 | The angles of a matrix |
| `func_0010BE18` | 1,256 | Lets him stand |

## Replaced: drawing

9 functions, 12,128 bytes. The port has code of its own for these, because they belong to the PS2's hardware or system.

| Function | Bytes | What it does |
|---|---:|---|
| `func_0030B870` | 4,652 | Sets up the screen |
| `func_0030CB30` | 988 | Sets up its two halves |
| `func_0030CF10` | 600 | Clears it |
| `func_0030D258` | 256 | Shows it |
| `func_0015DB30` | 692 | Draws a character of the debug text |
| `Gp_draw_poly4` | 1,136 | Draws a rectangle in one colour |
| `Gp_draw_polyFT4` | 1,820 | Draws a shape with a texture |
| `func_002D45B0` | 1,364 | Draws a movie's picture |
| `func_002D4340` | 620 | Queues it |

## Replaced: the C library

7 functions, 2,376 bytes. The port has code of its own for these, because they belong to the PS2's hardware or system.

| Function | Bytes | What it does |
|---|---:|---|
| `func_003A52F0` | 184 | Memset |
| `func_003A51F4` | 252 | Memmove |
| `func_003A57C4` | 280 | Strcpy |
| `func_003A5DA0` | 456 | Strncpy |
| `func_003A5678` | 332 | Strcmp |
| `func_003A5BD8` | 456 | Strncmp |
| `func_003A54D8` | 416 | Strchr |

## Replaced: the vector math library

1 function, 48 bytes. The port has code of its own for these, because they belong to the PS2's hardware or system.

| Function | Bytes | What it does |
|---|---:|---|
| `sceVu0TransMatrix` | 48 | Moves a matrix |
