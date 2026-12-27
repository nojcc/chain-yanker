# Game code

The port builds the game's own code from the decompilation where it can. So far that's:

- the code that starts the game
- the layouts, which are how the game shows pictures on the screen, such as the title and its menu
- the main loop, and the loop that runs [a room](#a-room) inside it
- the task manager, which runs the game's tasks, each in its own thread
- the functions that draw, the setup of the screen, and the fades
- the debug text, from the function that prints it to the picture
- the music, from the function that asks for a piece to the player that decodes it
- the [movies](movies.md#how-the-game-plays-them), from the function that starts one to the one that draws its picture
- the pads, from what the hardware sends to the buttons and directions that the game asks for
- the code that finds a file by its name and loads it: the file table, the read queue `cDvd`, and the heaps `cHeap` that its buffers come from

`game/game.h` in `chain-yanker` is how the program runs it: `Game_Start` once, then `Game_RunFrame` until the player quits. It plays the first movie, shows the logos, the title and its menu, and a new game opens the first room. That room has its scenery and the player, who only stands there, with the motion that he has for that. The [title screen's own code](#the-title-screen) is written for the port. [Functions left empty](left-out.md) lists what the game's code in the port calls and the port doesn't have.

## From start to the title screen

1. `func_0030B298` sets up the heaps, the random numbers and the game work, loads the file table, and registers the handler for the vertical blank. `func_0030B698` sets up two task managers, one for the game and one for its scripts.
2. `func_0030B728` clears the player's progress and starts the task `func_0030D358` in slot 3.
3. That task loads the system's file and the language's, then starts `cMc_taskBody` in slot 2, for the memory card.
4. That one turns into `func_0030DA08`, which plays [the first movie](movies.md#how-the-game-plays-them). Then it starts `func_002A5998`, the task that runs the title screen and the rest of the game, in slot 0, and `func_0030D5C8` in slot 3.
5. `func_0030D5C8` loads a file of effects, the objects that are always in memory and the player's files, then ends.

The game's code uses the files for the effects, the system and the language without looking whether they're there. So the port's `Game_Start` looks first, and the program quits with a message if one is missing.

## A room

Everything that the player sees after the first movie is a room, from the title screen to each place in a level. `func_002A5998` runs one after another. Each frame it calls the function for what it's doing, which is `state` in `cGame`:

| State | Function | What it does |
|---:|---|---|
| 0 | `GameInitObj_start` | Clears the last game's progress |
| 1 | `func_002A5BB8` | Waits for the startup's files, and sets up what uses them, such as the layouts and the vibration |
| 2 | `GameLoop_stageClearToState3` | Clears the checkpoint |
| 3 | `func_002A5EC0` | Starts a room |
| 4 | `cGame_gameLoop` | Runs a frame of it |
| 5 | `func_002A67D0` | [Leaves it](#from-one-room-to-another) |

A room starts in these steps:

1. `func_002C32F0` finds the room's record in a table of the executable, by its number. The record has three functions, for before the room is made, for when it's done, and for every frame. Each can be missing.
2. `func_0031CC48` loads the room's file. It's a [pack](formats.md) with the room's textures, scenery, lights, enemies and more. It goes into the heap that rooms use, which is emptied first.
3. `System_initPools` reads from that file how many objects the room needs, and makes the lists and the heaps for them.
4. Each part of the game takes what it needs from the file.

`cGame_gameLoop` then calls `Move` and `Trans` for each frame. `Move` steps every part of the game in turn, the objects and the room's own function among them. `Trans` draws. Most of what they call is empty in the port, so a room only has its [scenery](#scenery), [the player](#the-player) and what its own function shows. When a room's file asks for something that the port doesn't have, `Room_LogMissing` logs it, once for each kind.

`func_002A5EC0` is in `game/room.c`, with two things that the original doesn't have:

- **The room's own code.** On the disc most rooms have a module with code for that room, and `func_002BE708` puts its functions in the record. The port never runs a module's code. Its `func_002BE708` puts functions of the port in the record instead. Only the [title screen](#the-title-screen) has any.
- **A room that can't start.** If its file is missing or has no numbers for `System_initPools`, the program logs that and goes on with an empty screen. The original doesn't look.

## Scenery

A room's file has a pack with the models of its scenery and their textures. [Formats](formats.md#scenery) describes them. `func_0031D1B0` makes an object from each mesh:

1. `CreateObj` takes the memory for it from the room's heap, and adds it to the lists of objects.
2. `cModelNode_setupAlloc` gives it the mesh. The original also makes packets with all of its triangles here. The port gives the mesh to libps2host, with `Draw_PrepareMesh`.
3. `objScroll_init` reads from the mesh's description how it's drawn, moves and fades.

Each frame, `MoveObj` calls each object's method for moving, which is `func_00318B58` for scenery. `ObjTrans` calls the one for drawing, `cModel_Trans`. It leaves out what is hidden or too far away, makes what is almost too far away see-through, and queues the rest in the same [lists](#drawing) as the shapes. Meshes that hide what is behind them come first, and those that mix with it are drawn from the farthest to the nearest.

`func_00318B58` moves the textures of water and clouds, turns parts such as a windmill's sails, and lets the colours of others pulse or blink.

After the camera has moved, `ForwardListEntries_2C5470` goes through the parts that depend on it. Some turn to face the camera, either all the way or only around the vertical, such as a moon or the glow of a lamp. Others lie on a surface, such as a poster on a wall. They're lifted off it by a hundredth of the distance to the camera, so that they don't flicker into it.

`D_00450CE8` in the executable says which function is which method. `Game_LoadData` checks that the ones that the port calls are what it expects.

`game/scenery.c` has the functions without matching C code, and those that make packets. This is what it leaves out:

- Textures that turn.
- The dark scenery during some attacks.
- Whether a part is in front of the camera. The original's camera has three more matrices for that. The renderer leaves out the triangles that aren't in the picture, and a wide picture shows more than the original's.

`game/lights.c` reads the room's light, which multiplies the colours of the whole scenery, and its fog and sky. A room has eight settings, and the port uses the first. The original can fade from one to another. Some rooms have areas with their own fog. The fog changes by 4% a frame towards the one of the area that the player is in.

### The camera

`D_00463050` holds the game's cameras, and `D_005CAFF0` points to the one in use, which is the player's. Each frame `cCamera_move` calls its method for moving, shakes it, and makes its matrices with `cCamera_update`. The method, `cCamera_stepState`, follows the player. The port leaves it empty, so the camera stays where `cPlCamera_SetNormalZoomOutMode` puts it: behind the player, 4 units from a place that is a little above and to the right of the player.

### From one room to another

1. `cDoor_aimJump` says which room comes next, where the player starts in it, and how the screen goes dark. The title screen calls it through `cScenario_beginRoomJump_2C4548`. The places come from a file that the startup loads, which [formats](formats.md#places) describes.
2. Each frame `func_001FFE10` calls `func_002000F8`, which waits for the dark and then sets the game's state to 5.
3. `func_002A67D0` stops everything in the room and calls the function that the room left with `cScenario_SetRoomExitFunc`. The title screen frees its layout there. Then it waits until no sound plays, and frees the room's memory.
4. It sets the state to 3, which starts the next room, or to 2 when a new stage starts.

A door can also lead to another place in the same room. The port leaves that out. Leaving for the title screen restarts the game, as in the original.

Holding the buttons that restart the game only works while a flag allows it, and nothing in the port sets that flag. So nothing leads from the first room back to the title screen yet.

## The game's data

The game's code uses tables, names and addresses that are part of its executable: which files to load, which objects are always in memory, which buttons mean what. None of them are in this repository. `Game_LoadData`, in `game/data.c`, loads them from the player's `SLUS_215.03` before anything else runs.

It copies three sections of the executable, `.data`, `.sndata` and `.rodata`, to the addresses that they have on the PS2, so tables that point at other data are right as they are. A table of functions works too, as long as the port has the function that the game takes from it. The section with the game's own code, `.text`, is never loaded. The variables after the data, in `.sbss` and `.bss`, start as zeros.

Then it checks the names, the formats and the list of objects that the port's code uses, and the program quits with a message if something isn't what it should be, as in another version of the game. Function names, addresses and the constants inside a function are part of the code, and the port has those.

## A frame

`func_0030AC40` is the main loop on the PS2, where it never returns. The port splits it into `Game_Start` and `Game_RunFrame`, so that the program can handle its window between frames. Each frame:

1. waits until 2 vertical blanks have passed since the last frame, so the game runs at 29.97 frames a second. The game can ask for 1, which gives 59.94.
2. shows the last picture, takes the next one of a [movie](movies.md#how-the-game-plays-them), [starts a new picture](#the-screen), [draws](#drawing) everything that the last frame put in the lists, and empties them for this frame.
3. restarts the game if that was asked for. Holding L1, L2, R1, R2, Start and Select asks for it, but only when a flag allows it. The loop clears that flag at the start of every frame, so nothing the port has can ask.
4. prints figures about the textures, as [debug text](#debug-text), and goes on with the [fade](#fades).
5. reads the pads.
6. runs each task that isn't asleep, in the order of their slots.
7. steps the read queue and the [music](#music), and lets CRI's player read more of a movie.

On the PS2 the vertical blank interrupts whatever is running. In the port, `sceGsSyncV` waits for it and then calls the game's handler, `func_0030B148`. If the program is late, the handler runs once for each vertical blank it missed.

## Tasks

A task manager has a fixed number of slots: 4 for the game and 16 for scripts. `cTaskManager_execute` puts a function in a slot, and the next frame starts a thread for it. The manager then waits until the task calls `cTaskWork_sleep` or `cTaskWork_exit`, so only one task ever runs at a time.

The threads are real ones, but the port's [kernel stand-ins](stand-ins.md#threads) let only one run at a time, by the PS2's rules. Each has two stacks. The one that the game gives it, 12 to 32 KB in the PS2's memory, only holds the variables whose address is taken ([Translated code](translated-code.md)). Everything else is on a stack of 1 MB from the system.

## Pads

`func_002BE200` reads both pads once per frame, before the tasks run.

1. `func_0031A808` first sets a pad up: analog mode, vibration, then pressure. That takes 10 frames, during which nothing counts as held. It happens again when the pad's mode changes or it's unplugged.
2. After that it reads the pad with `scePadRead`, one of the [stand-ins](stand-ins.md#pad).
3. `func_0031B560` turns the 32 bytes into a `PadInput`, which `game/pad.h` describes: the held buttons, the ones that were just pressed or released, repeats while a button is held, the pressures, and the sticks as positions and angles.
4. `PadRec_update` turns the first pad's into the `PadRec` that the game uses, at 0x178 in the game work. It has a bit for each button and others for what a button is for, such as confirming, which depends on the language.

A stick counts from halfway out, and it's a direction button from about two thirds. Its angle in the world depends on the camera. The port's [camera](#the-camera) stays still, so that angle does too.

The game reads the second pad but converts it as one with nothing held, so it does nothing. That's how the original works.

Vibration has 32 places, and each holds a moment of it: which motors, how strong, how many frames to wait and how many to last. `func_0031BB80` steps them after the pads are read, and `scePadSetActDirect` gets the strongest for the next frame. Two things fill the places:

- **A moment:** `func_0012C348` starts one of 5 kinds. 42 functions of the player's moves call it.
- **A sequence:** the system's file has a table of them, which `cPadVib_init` finds. Each has points for the big motor and for the small one, with a frame and a strength. `cPadVib_setSeq` starts one, and the main loop calls `func_002BDBD0`, which works out the strengths between the points for each frame. The small motor is only ever on or off, so its strength adds up, and the motor runs for a frame each time that comes to 255.

Nothing starts any vibration in the port yet, because it doesn't have the player's moves. Nothing in the main program calls `cPadVib_setSeq`.

## Drawing

On the PS2, everything that the game draws is a packet for the graphics chip. A packet copies a texture to video memory, then says how to draw with it. The port has neither the chip nor its packets. The functions that would make one describe a shape instead, and [libps2host](../libps2host/README.md#drawing) draws it:

1. `Gp_draw_polyFT4` (a shape with a texture), `Gp_draw_poly4` (one in a single colour) and `func_0015DB30` (a character of the debug text) fill in a `Shape`, from `game/draw.h`. It goes in the memory that the game keeps for the packets of a frame, so a frame can draw as much as on the PS2.
2. `Game_QueueShape` puts it in one of 10 lists, which it shares with the meshes of the [scenery](#scenery). Each list has a number of places, and a shape's priority chooses one. Within a place, what was added last is drawn first.
3. In the next frame, `func_0031A538` goes through the lists and draws each shape with `Draw_Shape` and each mesh with `Draw_Mesh`, from `bindings/drawing.h`. It leaves out the last list unless the game is in PAL mode, and three others while a flag in the game work asks for that.

The game's code says how to draw with values for the chip's registers: which pixels count, by their opacity and their depth, how colours mix with the picture, and whether a texture repeats. The port's functions take the same values. If they ask for a way to mix colours that nothing in the port uses yet, that's logged once. The game also changes one of the values after a shape was queued, which works because a `Shape` has it at the same place as the packet.

[Images](images.md#in-the-port) says how a file becomes a texture.

`Gp_draw_poly4` and `Gp_draw_polyFT4` can also draw in the world. The port only has the part for the screen.

### Larger and wider pictures

The game's places on the screen are always those of the PS2, 512 across and 448 down. The [settings](BUILDING.md#drawing) can ask for more pixels, or for a window that's wider than a television. A wider picture has more on both sides:

- **Shapes in a single colour** can cover the sides. Fades do.
- **Shapes with a texture** only show where the PS2 would show them. So menus and movies are in the middle, in the same proportions as on a television, and whatever waits next to the screen stays hidden.

## The screen

The PS2 draws each picture into one part of video memory. At a vertical blank it copies the finished picture to another part, which is the one that the television shows. The copy mixes lines that are next to each other, so that thin ones don't flicker on an interlaced television. That makes the picture a little softer.

The port shows a picture as it was drawn, so it's sharper than on the PS2. `game/display.c` has what is left of these functions:

- `func_0030CAA0` starts a picture in the background colour.
- `func_0030CB30` takes that colour from the game work, for the next picture.
- `func_0030B870` works out two values from the height of the picture, which the game uses to find places on the screen.
- `func_0030D258`, which clears the video memory, and `func_0030CF10`, which describes the textures that effects draw into, do nothing.

The game work can also ask for a mode with half as many lines, and move the picture on the television. The port has neither of them, nor the sizes for PAL. Nothing in the decompilation asks for that mode.

## Fades

`classFADE` fades the screen from one colour to another. The game has one, `D_00747470`. `classFADE_start` takes the two colours, the number of frames and how to combine them with the picture: mix, add or take away. `func_00307388` runs once per frame, and queues a rectangle in the colour of that frame in front of the rest. `func_0015C928` makes its corners. In the port it's wide enough for the [widest window](#larger-and-wider-pictures).

- The colours have an opacity, where 0x80 already hides everything. A fade to an opacity of 0xFF is therefore black about halfway through.
- Like everything the game draws, a fade shows up in the next frame's picture.
- The debug text is drawn after the fade, so it stays bright.
- A fade can stay when it's finished, until something ends it, or end by itself.

29 functions of the game's program start a fade, in the menus, the levels and the events, which the port doesn't have yet. The title screen does too. The program's `--fades` option shows fades alone, in place of the title screen: `Game_RepeatFades` gives the screen a colour and calls `classFADE_start` to go to black and back, with the arguments that the game's own screens use.

## Screen filters

`classCFILTER_TAG_Filter_main` runs up to 13 passes over the finished picture, for example to blur or glow. The port has none of them yet.

All but one of them read the picture that was drawn before, in another format than the one it was drawn in:

| Pass | Reads opacity as palette numbers | Reads 32-bit pixels as 16-bit, or the reverse | Reads depth |
|---|---|---|---|
| `func_00299DE0` | Yes | Yes | Yes |
| `func_0029AC10` | Yes | Yes | |
| `func_0029BAB8` | Yes | Yes | |
| `cFILTER_remapChannels` | Yes | Yes | |
| `func_002A1640` | Yes | Yes | |
| `func_002A1BF8` | Yes | Yes | |
| `func_0029DA70` | Yes | | |
| `func_0029E2C0` | Yes | | |
| `func_0029E8E0` | Yes | | |
| `func_002A0C60` | Yes | | |
| `func_002A10E8` | Yes | | |
| `func_002A39A8` | Yes | | |

`cFILTER_drawOverlayStrips` only draws a texture over the picture. Nine of the passes in the table have no matching C code: `func_0029BAB8`, `func_0029DA70`, `func_0029E2C0`, `func_0029E8E0`, `func_002A0C60`, `func_002A10E8`, `func_002A1640`, `func_002A1BF8` and `func_002A39A8`. What is said of them comes from the formats in their instructions. Outside the filters, `func_002F1758` copies depth back to the processor.

## The title screen

The title screen is [a room](#a-room). Its code is in a module that the game loads from the disc, `dll/debugoptimize/r020.rel`, and the decompilation doesn't have it. `game/title.c` is written for the port and follows what the module does:

1. The logos fade in and out. A button cuts one short.
2. The title waits for a button. Pictures glow by changing their opacity with the sine of an angle.
3. The menu has three items, which slide when another one is selected. The choice of a level works the same way. Its last item is locked until the game unlocks it.
4. After a level is chosen, the title fades to black.

What it reads from the player's copy of the module are the name of the layout and two tables, with the place and the size of each item for each selection. If the module or the layout can't be used, the program logs it and goes on without a title screen. The title screen has nothing from its room's file, but it starts after that has loaded, as in the original.

Three things lead out of the title screen. The port doesn't have the code behind the last two:

| Choice | What happens |
|---|---|
| A new game, once a level is chosen | The game leaves for [the first room](#from-one-room-to-another) |
| Loading a game | The screen fades to black, and the menu comes back, as when the player leaves the original's screen without loading |
| The options | The same. In the original the options' own code fades the menu back in, so the port adds that |

## Music

The sound manager, `cSnd`, plays both music and [sound effects](#sound-effects). `docs/sound.md` describes [the files](sound.md#adx) and [the table](sound.md#the-table-of-music) that lists them.

1. `func_002C9D20` sets up the manager when the game starts. `func_0030DA08` calls `cSnd_LoadStartupBanks`, which loads the first table of music.
2. A piece of music that plays has a node, one of 16. `cSnd_BgmEventSet` makes one that's ready but waits, `cSnd_BgmEventStart` starts it, or makes one that plays at once, and `cSnd_BgmEventFade` fades it. Starting another piece stops the last one.
3. `cSnd_update` steps every node once per frame: it starts the player, moves the volume along a fade, and frees the node when the music has ended. Then it lets the player [read and decode more](stand-ins.md#playing-music).
4. Under the nodes is a layer that knows the player and the volumes, from `func_00372CB0` to `func_003741B0`. It's the first few fields of a node, which it reads by their offsets.

The title screen gets its music ready during the logos, starts it with the title, and fades it over 60 frames when the player chooses a menu item.

Music gets quieter while there's a menu over the game. A restart stops it and loads the table again. If the player's copy has no table, or one that can't be used, the port goes on without music. The original waits for it forever.

Not in the port are music with several tracks that play together, music that's played from memory, and the music that a level picks by the place and the fight.

## Sound effects

`docs/sound.md` describes [the banks](sound.md#banks-of-effects) and [the driver](sound.md#the-sound-driver).

1. `cSnd_LoadStartupBanks` loads the two banks that are always there, and `func_002CABE8` the one for the room when it starts. A room without a bank gets the one for any room. `cSnd_update` steps the loading of each bank once per frame.
2. `cSnd_SeCall_2CB8A0` plays an effect: a bank, a number, a volume and a pan, which are the effect's own if they're -1, and how many frames to wait. It takes one of 64 places, and returns an ID that `cSnd_SeFadeOut` stops the effect with. An effect whose bank isn't there is left out.
3. `cSndSeVoice_Setup` decides whether it plays, and which one. An effect can have others that take its place at random, not one that was played a short while ago, and a pause before it plays again. Some numbers of the first bank are the player's, in the other bank.
4. `cSnd_flushPendingSe` steps the effects once per frame: it starts them, and frees their places when they've ended. Then `func_00375380` steps the driver and `func_00375500` sends its orders.

The title screen plays effects when a logo appears, when an item is selected, confirmed or cancelled, when the screen to load a game opens, and when a level starts.

A restart stops every effect and loads the banks again. If a bank is missing or can't be used, the port goes on without it.

Not in the port are effects that CRI's library plays, sequences, and a place in the world, which needs the player: every effect sounds as if it's at the listener.

## Layouts

A layout is a set of pictures, up to four levels in front of or behind the middle. `cIDManager` finds layouts and textures in a [layout file](images.md#layouts), and `cIDBase` shows one:

- `cIDBase_initialize` makes an entry for each picture, which holds its place, size, angle and colour. An entry can follow another one, its parent. `cIDBase_getIDWork` finds an entry by its number, and code such as the title screen's then changes it.
- `cIDBase_move` works out where everything is in this frame, and steps the animations: along a path, in size, in angle, between two colours, and through the parts of a texture.
- `cIDBase_trans` goes through the levels and draws each entry. It starts at the front, because what is added last to a place in a [list](#drawing) is drawn first. A picture is drawn by `func_002C5EA8`, which turns it, and `Gp_draw_polyFT4`, which queues it.

The original moves everything it draws this way by one pixel to the right and down, so the first column and row of a picture as large as the screen stay black.

An entry can also be text, an icon, a window or a set of sprites. The title screen has none of them, so the port leaves those out.

## Debug text

`printf_2E0DA8` prints text at a place on the screen, in one of 8 colours. Six of the game's functions call it, but the original never shows any of it:

- `func_002E0AD8`, which says whether a group's text is hidden, always returns 1.
- Nothing copies the font to video memory, although `FileBuf_init` loads it.
- A frame draws at most 2,049 characters, and nothing sets the count back.

The port makes up for all three: with the program's `--debug-text` option, with `func_0015DB30`, which always draws with the font, and with `Game_ResetText`. Everything between is the game's code, or follows it:

1. `func_002E0C80` formats the text and cuts it off at the edge of the screen.
2. `func_002E0F18` goes through the characters. For each it calls `func_0015DB30`, which queues a rectangle with one character of the font for [drawing](#drawing).

The text is five lines about the textures from the main loop, whose figures don't count the title screen's textures, and one with the number of objects in the room.

## What's left out

The code in the port calls functions that the port doesn't have. `game/outside.c` has an empty version of each, and [Functions left empty](left-out.md) says what they're for. The `--list-calls` option prints each one the first time the game calls it.

The restart also skips what stops the parts that the port doesn't have: modules, events, collisions, hits and lights. The main loop skips functions for debugging and screenshots.

## How a file is loaded

1. `func_001FF858` loads `_DATA.AFS` as partition 0 and reads `GODHAND.FST`, the list of the files in it.
2. `cDvd_ReadAlloc` finds the file's number by its path (`func_001FFA68`), takes a buffer from a heap and adds a job to the queue.
3. `cDvd_step` starts the waiting job with the highest priority. It opens the file with `func_00323918`, the CRI function the port has a [stand-in](stand-ins.md) for, and reads it.
4. The next call finds the read finished, closes the file, shrinks the buffer to the file's size and starts the next job.

Things to know when calling it:

- The list's file sizes are rounded up, usually to 64 bytes. A size is 24 bits in units of 16 bytes, so a file of 256 MB or more doesn't fit, and can't be loaded this way.
- A file has to fit in a heap. The largest movies don't, but the game doesn't load [movies](movies.md) this way.
- The queue has 32 places. When all are taken, the next request reads everything that's waiting before it returns.
- A request for a file that isn't in the list returns 0. So does one whose file can't be opened, but the caller's buffer is allocated then.

## How it's built

All of the game's code in the port, the decompilation's and the port's own, has 4-byte pointers, as on the PS2. A script [translates](translated-code.md) it at build time. It works on a block of memory that is laid out like the PS2's, where the game's variables, heaps and structs have the addresses and sizes that they have there. So code that finds a field by its offset, keeps an address in an `int` or turns the offsets in a file into addresses is right as it is.

A file of the decompilation usually holds unrelated functions, which call code that the port can't build yet. `scripts/decomp_functions.py` writes copies to the build folder that hold only the functions listed in `chain-yanker/decomp-functions.txt`, and in `decomp-library-functions.txt` for Sony's libraries. The decompilation itself is never changed.

- **Declarations.** The decompilation calls some functions without declaring them, and C then assumes that they return an `int`, which is as good as a pointer here. Only a function that takes any number of arguments has to be declared, because ARM passes those in another way. `game/decomp.h` in `chain-yanker` does that, and is included ahead of every copy.
- **Edits.** `chain-yanker/decomp-fixes.json` lists small edits to the copies, with the reason for each. An edit has to match exactly once, so the build stops if the decompilation changes that code.
- **`long`.** It has 64 bits on the PS2 and on macOS and Linux, but only 32 on Windows, so the copies have `long long`.
- **Struct checks.** The decompilation checks the sizes and offsets of its structs. The copies keep the checks, so the build stops if one fails.

The edits are for what 4-byte pointers don't solve:

- **Arguments that only the PS2 passes.** Some functions call another one without an argument that is still in its register. On other systems it's lost, so the edits add it. Nine functions do this.
- **Order.** `cSndBgmNode_FadeIn` and `cSndBgmNode_FadeOut` pass their arguments in another order than `func_003735E0` declares. That makes no difference on the PS2, which has separate registers for `float`s and counts them on their own.
- **What the port doesn't have.** Effects that CRI's library plays, sequences, debug messages and the timer that measures a frame are left out.

An update of the decompilation that renames or moves one of these functions, or changes edited code, also stops the build until the lists are updated.

## The floor

What the player walks on and can't walk through isn't the scenery. A room's file has it in a [part of its own](formats.md#floors-and-walls), as triangles and squares in a grid. `func_0012E670` finds that when a room starts, and `InitZeroAndSetup_12E800` forgets it when the room ends.

`ChkLine` looks for the first of them between two places. The caller can choose between walls, floors and ceilings, leave out some surfaces, and ask for one result or for every surface on the way:

1. For one result, it cuts the line into parts of 8 units and tries each in turn.
2. `func_0012ED60` finds the cells of the grid around a part, and goes through the faces that they list.
3. `func_0012F750` checks a face once for each part, unless it's turned the other way. `func_00136458` does that for triangles and `HitProbe_probeHitPoint` for squares. It keeps the nearest.

`game/floor.c` has the ones that the decompilation has no C for. Objects that can't be walked through are in a list of their own, which `func_00130700` goes through. The port doesn't have those yet.

## Models with bones

`cModel_setupModel` makes a model from its [file](formats.md#models): a node for each mesh, and one set of bones for all of them. Each bone hangs from another one or from the model. `cModel_calcParts` finds where each is in the world.

`cModel_Tag_set_rate` queues the meshes. libps2host gets a matrix for each bone, and bends and lights the mesh with them. The model keeps two sets of these matrices, because the picture of a frame is drawn in the next one.

`func_0014D828` chooses the lights. A room's setting has a list of them. Some shine in one direction and some from a place, and some only shine on certain models. A light gets weaker with the distance. The three strongest at the model's place shine on it, with the light that comes from everywhere. Where a light falls straight on a mesh it has all of its colour, and less where it falls at an angle.

This is what the port leaves out:

- Reflections, and the shadows that a light throws.
- Models that are see-through in one piece, and meshes with a pass or a light of their own.
- Fog by the distance of the whole model. The port works it out for each pixel, as for the scenery.

## Motions

A [motion](formats.md#motions) moves the bones of a model. `setMotionInfo` starts one, and `moveMotion` goes on with it for a frame:

1. `Motion_seq_ctr` reads the motion's sequence, which can change its speed and set flags in some of its frames. In the original it also plays sounds and effects. The port logs once when a motion has some.
2. `func_00158328` puts each bone where the motion has it. A bone without a track keeps its place and angle.
3. The difference from the last frame is how far the whole model moves, for the object to add to its own place.
4. After the last frame, a motion that repeats goes on from the start. The first frame has the same pose as the last, so it doesn't show twice.

A new motion can take some frames to go over from the pose before. `setMotionInfo` keeps that pose, and `cModel_calcParts` shows a part of each.

A motion doesn't say how a leg bends, only where its foot is. `func_00152448` finds the legs when a motion starts, and measures their bones. `IK_InverseKinematics` lifts a foot that is lower than the floor under it, and then turns the thigh and the shin so that they reach it.

The port has no curves of kinds 4 and 5 for motions, and logs when it finds one.

## The player

`func_0031C4E0` makes the player when a room starts. In the title's room that's an object without a model. In the others, `func_00107F58` makes his model from one of the startup's files, and chooses the meshes for his clothes. The pieces that hang at his waist are an object of their own, which follows one of his bones. `func_0031C5C0` then puts him where the room starts. It looks for the floor from a little above that place to 5 units below it, and puts the camera behind him.

`func_00108AB0` goes on with him for each frame. The port's only lets him stand: it doesn't read the pad, and he can't fall, be hit or hold anything. `func_0010BE18` chooses between the two [motions](#motions) that he stands with. Now and then it's the second one, once. He has others for when his power is full or in use. `func_0010BE18` then turns and moves him as the motion does. After that come the meshes for his hands, his bones and his legs.

The start of a new game also plays a scene in the first room, which is in that room's own code. The port doesn't have that, so he stands at the room's starting place from the first frame.

## Where the functions come from

| | Functions |
|---|---:|
| The decompilation's code, unchanged | 623 |
| The decompilation's code, with edits | 23 |
| Written for the port: no matching C code | 95 |
| Written for the port: the matching code is C++, which the [translator](translated-code.md) can't read | 3 |
| Written for the port: the matching code depends on something that only the PS2 has | 22 |
| Written for the port: the matching code also does something the port doesn't have | 7 |
| Written for the port: C library | 11 |
| Written for the port: a switch in place of a fixed answer | 1 |

A function counts as edited when an edit changes its own lines, not only a declaration above it. The title screen's own code isn't in this table, because the decompilation has none of it. The [vector math](stand-ins.md#vu0-math) isn't either.

**No matching C code:** `func_0030AC40` (the main loop), `func_0030B090` (ask for a restart), `func_0030B420` (stop everything for a restart), `func_0030F518` (a random number from 0 to 1), `func_001FF858` (load the file table), `func_00201290` (start the next job), `func_0031B560` (convert a pad's data), `capVu0Atan2` (the angle of a vector), `Adjust_theta` (bring an angle into a half turn either way) and `func_0015DB30` (draw a character of the debug text). For the [rooms](#a-room), they are `func_002A5EC0` (start one), `func_002BE708` (load its module), `func_002A67D0` (leave one), `func_002000F8` (go through a door) and `cCamera_update` (make the camera's matrices). For the [screen](#the-screen), they are `func_0030B870`, `func_0030CB30`, `func_0030CF10` and `func_0030D258`. For the fades, they are all of `classFADE` (`func_003077B0`, `func_003077E8`, `func_00307878`, `func_00307388` and the four with names) and `Gp_draw_poly4`. For the layouts, they are `cIDBase_getIDWork` (find an entry), `func_002ACF30` (give back entries), `cIDBase_transTex` and `Gp_draw_polyFT4` (draw a picture), `func_002ABDC0` (go through the parts of a texture), `func_002AC6E0` and `func_002AC878` (follow a curved or a straight path), and `capVu0Sin` and `capVu0Cos`. For the music, they are `func_002CAF28` (the volumes under a menu) and `cSnd_BgmControl` (step every node). For the effects, they are `cSndMemHeap_Alloc` (take a part of the sound processor's memory), `func_002CABE8` (load the room's bank), `cSndSeVoice_Setup` (choose the effect that plays), `func_00377FA0` (a random number), `SdeVmngOpenForIss` (find a voice for an effect), and `func_003781F8` and `func_00378398` (the volume and the pitch for a distance). For the movies, they are `func_002B5028` (fill the lists), `func_002D3C78` (set up a track), `func_002B4A50` and `func_002D3750` (go on with all movies, and with one), and `func_002D45B0` and `func_002D4340` (describe the picture's rectangle, and queue it). For the [floor](#the-floor), they are `ChkLine` (find the first thing between two places), `func_0012F750` (check one face), `func_00136458` (find where a line goes through a triangle), and `func_00136030` and `func_001361A0` (find whether a place is inside a triangle or a square). For [models with bones](#models-with-bones), they are `cModel_setupModel` (make one), `func_00149C20` (make its bones), `func_0014BFE0` and `func_0014C328` (list them, which the port does in one function), `func_001501D0` (find where a bone is), `func_00156D70` (go from one matrix to another), `MtxInverse`, `cModel_Tag_set_rate` (queue the meshes), and `func_0014D828` and `func_0014DFD8` (find the lights that shine on a model, and what one of them does). For [motions](#motions), all in `game/motion.c`, they are `setMotionInfo`, `moveMotion`, `Motion_seq_ctr`, `func_00158328` (put the bones where a motion has them), `func_00158198` (put them where the file of the model has them), `func_00158CD0` and `func_00158FC8` (the value of a curve in bytes, and in shorts), `func_00159AD0` (the same for a frame soon after the last one), `func_00156508` and `func_00156550` (read floats of 16 bits), `func_00152448`, `IK_InverseKinematics` and `func_00153158` (find, place and bend legs), and `func_00147C88` (the angles of a matrix, for one of its six orders). For [the player](#the-player), they are `func_00107F58` (make him), `func_00108AB0` (go on with him for a frame), `func_0010BE18` (let him stand) and `func_0031C5C0` (put him in the room). Each of them can go once the decompilation has it. They follow the original's behaviour. `capVu0Sin` and `capVu0Cos` use the C library instead of the original's polynomials. `capVu0Atan2` uses the C library instead of the original's polynomial, and the results differ by less than 0.000001.

**The matching code is C++:** `func_0012ED60`, which goes through the cells of the [floor](#the-floor), and `Quaternion_SetCoordinateRotationZ` and `func_0015ABA0`, which make a turn from two directions.

**Depends on something that only the PS2 has:**

| Function | Why |
|---|---|
| `LoadAndWaitReady_1FFBF0`, `AllocSlotEntry_1FFC60` | Load a file without saying whether that worked, because the disc always has it. The port's are part of `func_001FF858`, which does say |
| `VecRotVec` | Calls a function that passes its arguments on by leaving them in their registers |
| `func_002018D0` | Reads from address 0x84 if the last file couldn't be opened. The port has no memory there |
| `func_0030ECF8` | Says where the heaps are. The port's are twice as large, so that larger files can be loaded, and that's more memory than the PS2 has |
| `__do_global_ctors` | Calls the functions in a table that the PS2's linker made. The port's calls the constructors of the objects it has |
| `func_0031A0E8`, `func_0031A338`, `func_0031A538`, `func_0030CAA0`, `func_0030B148` | Make the lists of [packets](#drawing), send them, and show the picture that the graphics chip draws |
| `cModelNode_setupAlloc`, `cModel_Tag_set_scr`, `func_00319CC0` | Make the packets for a mesh, queue them, and choose the program of the vector unit that draws them. The port queues the [mesh itself](#scenery) |
| `func_0030FE68` | Makes any kind of object. The port only has the code for scenery and the player |
| `sceGsResetGraph` | Writes to the registers of the graphics chip. The port's only chooses between the NTSC and the PAL rate |
| `Forward2D2F78_2D3020`, `func_002D30E0`, `BankTable_isKeyFree` | Queue copies to the second processor and wait for them. The port's sound driver takes them at once |
| `sndDrv_start`, `func_003758E8`, `func_00375500` | Start the sound module on the second processor and send it orders |
| `printf_2E0DA8` | Finds its arguments by where the PS2's compiler puts them |

**Also does something the port doesn't have:** `func_002C9D20`, `func_002CA040`, `func_002CA220`, `cSnd_update` and `cSnd_LoadStartupBanks` also handle the PS2's second processor, CRI's threads and other kinds of music. `func_00375380` also steps sequences and sound that's streamed from the disc.

**C library:** `func_003A52F0`, `func_003A57C4`, `func_003A5678`, `func_003A9470`, `func_003A6C58`, `func_003A7AE8`, `func_003A5BD8`, `func_003A54D8`, `func_003A5DA0`, `func_003A51F4` and `func_003A19F8` are `memset`, `strcpy`, `strcmp`, `strtok`, `sprintf`, the part of `sprintf` that takes a list of arguments, `strncmp`, `strchr`, `strncpy`, `memmove` and `sinf`. The two for `sprintf` stop at the end of the text's buffer.

## Tests

`tests/game_effects_test.cpp`, `tests/game_files_test.cpp`, `tests/game_floor_test.cpp`, `tests/game_loop_test.cpp`, `tests/game_movie_test.cpp`, `tests/game_music_test.cpp`, `tests/game_player_test.cpp`, `tests/game_room_test.cpp`, `tests/game_screen_test.cpp`, `tests/game_text_test.cpp` and `tests/title_test.cpp` check all of this on small made-up games, without a window. Their file names and tables are made up too. `tests/game_pad_test.cpp` checks the pads with a simulated gamepad. The tests also run with the compiler's [run-time checks](BUILDING.md#run-time-checks).
