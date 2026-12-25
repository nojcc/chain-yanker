# Game code

The port builds the game's own code from the decompilation where it can. So far that's:

- the code that starts the game
- the layouts, which are how the game shows pictures on the screen, such as the title and its menu
- the main loop
- the task manager, which runs the game's tasks, each in its own thread
- the setup of the screen, and the fades
- the debug text, from the function that prints it to the picture
- the music, from the function that asks for a piece to the player that decodes it
- the [movies](movies.md#how-the-game-plays-them), from the function that starts one to the packet that draws it
- the pads, from what the hardware sends to the buttons and directions that the game asks for
- the code that finds a file by its name and loads it: the file table, the read queue `cDvd`, and the heaps `cHeap` that its buffers come from

`game/game.h` in `chain-yanker` is how the program runs it: `Game_Start` once, then `Game_RunFrame` until the player quits. It plays the first movie, shows the logos, the title and its menu, and stops there. The [title screen's own code](#the-title-screen) is written for the port.

## From start to the title screen

1. `func_0030B298` sets up the heaps, the random numbers and the game work, loads the file table, and registers the handler for the vertical blank. `func_0030B698` sets up two task managers, one for the game and one for its scripts.
2. `func_0030B728` clears the player's progress and starts the task `func_0030D358` in slot 3.
3. That task loads the system's file and the language's, then starts `cMc_taskBody` in slot 2, for the memory card.
4. That one turns into `func_0030DA08`, which plays [the first movie](movies.md#how-the-game-plays-them). Then it starts `func_002A5998`, the task that runs the title screen and the rest of the game, in slot 0, and `func_0030D5C8` in slot 3.
5. `func_0030D5C8` loads a file of effects, the objects that are always in memory and the player's files, then ends.

The port has all of these but `func_002A5998`. Its version of that task, in `game/title_loop.c`, runs the [title screen](#the-title-screen) and nothing else.

## The game's data

The game's code uses tables and names that are part of its executable: which files to load, which objects are always in memory, which buttons mean what. None of them are in this repository. `Game_LoadData`, in `game/data.c`, reads them from the player's `SLUS_215.03` before anything else runs, by their addresses in the PS2's memory. `game/data.h` lists them.

It checks what it reads, and the program quits with a message if something isn't where it should be, as in another version of the game. Function names, addresses and the constants inside a function are part of the code, and the port has those.

## A frame

`func_0030AC40` is the main loop on the PS2, where it never returns. The port splits it into `Game_Start` and `Game_RunFrame`, so that the program can handle its window between frames. Each frame:

1. waits until 2 vertical blanks have passed since the last frame, so the game runs at 29.97 frames a second. The game can ask for 1, which gives 59.94.
2. shows the last picture, takes the next one of a [movie](movies.md#how-the-game-plays-them), [sets up the display](#the-screen), sends the packets that the last frame made, which draws a new picture, and empties the lists for this frame.
3. restarts the game if that was asked for. Holding L1, L2, R1, R2, Start and Select asks for it, but only when a flag allows it. The loop clears that flag at the start of every frame, so nothing the port has can ask.
4. prints figures about the textures, as [debug text](#debug-text), and goes on with the [fade](#fades).
5. reads the pads.
6. runs each task that isn't asleep, in the order of their slots.
7. steps the read queue and the [music](#music), and lets CRI's player read more of a movie.

On the PS2 the vertical blank interrupts whatever is running. In the port, `sceGsSyncV` waits for it and then calls the game's handler, `func_0030B148`. If the program is late, the handler runs once for each vertical blank it missed.

## Tasks

A task manager has a fixed number of slots: 4 for the game and 16 for scripts. `cTaskManager_execute` puts a function in a slot, and the next frame starts a thread for it. The manager then waits until the task calls `cTaskWork_sleep` or `cTaskWork_exit`, so only one task ever runs at a time.

The threads are real ones, but the port's [kernel stand-ins](stand-ins.md#threads) let only one run at a time, by the PS2's rules. Each gets a stack of 1 MB, because the game's own, 12 to 32 KB, are too small for other systems.

## Pads

`func_002BE200` reads both pads once per frame, before the tasks run.

1. `func_0031A808` first sets a pad up: analog mode, vibration, then pressure. That takes 10 frames, during which nothing counts as held. It happens again when the pad's mode changes or it's unplugged.
2. After that it reads the pad with `scePadRead`, one of the [stand-ins](stand-ins.md#pad).
3. `func_0031B560` turns the 32 bytes into a `PadInput`, which `game/pad.h` describes: the held buttons, the ones that were just pressed or released, repeats while a button is held, the pressures, and the sticks as positions and angles.
4. `PadRec_update` turns the first pad's into the `PadRec` that the game uses, at 0x178 in the game work. It has a bit for each button and others for what a button is for, such as confirming, which depends on the language.

A stick counts from halfway out, and it's a direction button from about two thirds. Its angle in the world depends on the camera. The port has no camera yet, so that angle is the stick's own.

The game reads the second pad but converts it as one with nothing held, so it does nothing. That's how the original works.

Vibration has 32 places, and each holds a moment of it: which motors, how strong, how many frames to wait and how many to last. `func_0031BB80` steps them after the pads are read, and `scePadSetActDirect` gets the strongest for the next frame. Two things fill the places:

- **A moment:** `func_0012C348` starts one of 5 kinds. 42 functions of the player's moves call it.
- **A sequence:** the system's file has a table of them, which `cPadVib_init` finds. Each has points for the big motor and for the small one, with a frame and a strength. `cPadVib_setSeq` starts one, and the main loop calls `func_002BDBD0`, which works out the strengths between the points for each frame. The small motor is only ever on or off, so its strength adds up, and the motor runs for a frame each time that comes to 255.

Nothing starts any vibration in the port yet. It doesn't have the player's moves, or `func_002A5BB8`, which calls `cPadVib_init` after the title screen. Nothing in the main program calls `cPadVib_setSeq`.

## The screen

The game draws each picture into one buffer of video memory, 512 by 448 pixels with a 16-bit depth buffer. The television shows another one of the same size.

1. `func_0030B870` makes a packet that copies the picture. It draws it three times: in half its brightness, then a quarter each a little higher and a little lower. How far is one of the values that the port reads from the player's copy. That mixes neighbouring lines, so that they don't flicker on an interlaced television. The top and bottom of the picture have a neighbour on one side only, so they're a little darker.
2. `func_0030B148`, the handler for the vertical blank, sends the packet. So a picture is shown while the next one is drawn.
3. `func_0030CAA0` calls `func_0030B870` for the next copy, then `sceGsSwapDBuff`, which sets the registers that choose what is shown and what is drawn into, and clears the picture to the background colour.
4. `func_0030CB30` prepares those registers for the next frame. It starts from the defaults of Sony's library and changes the addresses of the buffers, the depth of the picture and the background colour. Two fields of the game work move the picture on the television.

In the port, `sceGsPutDispEnv` writes the registers for what is shown to [libps2host](../libps2host/README.md#graphics), and `Ps2_ShowDisplay` shows that part of video memory in the window, after each frame's vertical blank. The picture fills a window of 4 by 3, wherever the registers place it on the television.

A flag in the game work turns the mixing off. Another one asks for a mode with half as many lines. Nothing in the decompilation sets it, so the port leaves that mode out, along with the sizes for PAL.

## Fades

`classFADE` fades the screen from one colour to another. The game has one, `D_00747470`. `classFADE_start` takes the two colours, the number of frames and how to combine them with the picture: mix, add or take away. `func_00307388` runs once per frame, and queues a rectangle in the colour of that frame in front of the rest. `func_0015C928` makes its corners, and `Gp_draw_poly4` the packet.

- The colours have an opacity, where 0x80 already hides everything. A fade to an opacity of 0xFF is therefore black about halfway through.
- Like everything the game draws, a fade shows up in the next frame's picture.
- The debug text is drawn after the fade, so it stays bright.
- A fade can stay when it's finished, until something ends it, or end by itself.

29 functions of the game's program start a fade, in the menus, the levels and the events, which the port doesn't have yet. The title screen does too. The program's `--fades` option shows fades alone, in place of the title screen: `Game_RepeatFades` gives the screen a colour and calls `classFADE_start` to go to black and back, with the arguments that the game's own screens use.

`Gp_draw_poly4` can also draw a shape in the world. That needs the camera, so the port only has the part for the screen.

## Screen filters

`classCFILTER_TAG_Filter_main` runs up to 13 passes over the finished picture, for example to blur or glow. The port has none of them yet. [The library](../libps2host/README.md#graphics) can draw in the formats that they need: 16-bit pictures, opacity read as the numbers of a palette, and depth read as a picture.

All but one of them read a picture that was drawn before in another format. At a resolution above 1 the library does that through a copy in the PS2's resolution, so what these passes add has no more detail than on the PS2. Only opacity can keep its full resolution, if the pass doesn't draw into the picture that it reads:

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

`cFILTER_drawOverlayStrips` only draws a texture over the picture, so it keeps the full resolution. Nine of the passes in the table have no matching C code: `func_0029BAB8`, `func_0029DA70`, `func_0029E2C0`, `func_0029E8E0`, `func_002A0C60`, `func_002A10E8`, `func_002A1640`, `func_002A1BF8` and `func_002A39A8`. What is said of them comes from the formats in their instructions. Outside the filters, `func_002F1758` copies depth back to the processor.

## The title screen

The game treats its title screen as a room, like a level. The code of a room is in a module that the game loads from the disc, `dll/debugoptimize/r020.rel` for this one, and the decompilation doesn't have it. `game/title.c` is written for the port and follows what the module does:

1. The logos fade in and out. A button cuts one short.
2. The title waits for a button. Pictures glow by changing their opacity with the sine of an angle.
3. The menu has three items, which slide when another one is selected. The choice of a level works the same way. Its last item is locked until the game unlocks it.
4. After a level is chosen, the title fades to black.

What it reads from the player's copy of the module are the name of the layout and two tables, with the place and the size of each item for each selection. If the module or the layout can't be used, the program logs it and goes on without a title screen.

Three things lead out of the title screen, to code that the port doesn't have:

| Choice | What happens |
|---|---|
| A new game, once a level is chosen | The original leaves for the first level. The port goes back to the title |
| Loading a game | The screen fades to black, and the menu comes back, as when the player leaves the original's screen without loading |
| The options | The same. In the original the options' own code fades the menu back in, so the port adds that |

`game/title_loop.c` is temporary. It calls the title screen once per frame, in place of the game's room system, which will replace it.

## Music

The sound manager, `cSnd`, plays both music and [sound effects](#sound-effects). `docs/sound.md` describes [the files](sound.md#adx) and [the table](sound.md#the-table-of-music) that lists them.

1. `func_002C9D20` sets up the manager when the game starts. The task of the title screen calls `cSnd_LoadStartupBanks`, which loads the first table of music.
2. A piece of music that plays has a node, one of 16. `cSnd_BgmEventSet` makes one that's ready but waits, `cSnd_BgmEventStart` starts it, or makes one that plays at once, and `cSnd_BgmEventFade` fades it. Starting another piece stops the last one.
3. `cSnd_update` steps every node once per frame: it starts the player, moves the volume along a fade, and frees the node when the music has ended. Then it lets the player [read and decode more](stand-ins.md#playing-music).
4. Under the nodes is a layer that knows the player and the volumes, from `func_00372CB0` to `func_003741B0`. It's the first few fields of a node, which it reads by their offsets.

The title screen gets its music ready during the logos, starts it with the title, and fades it over 60 frames when the player chooses a menu item.

Music gets quieter while there's a menu over the game. A restart stops it and loads the table again. If the player's copy has no table, or one that can't be used, the port goes on without music. The original waits for it forever.

Not in the port are music with several tracks that play together, music that's played from memory, and the music that a level picks by the place and the fight.

## Sound effects

`docs/sound.md` describes [the banks](sound.md#banks-of-effects) and [the driver](sound.md#the-sound-driver).

1. `cSnd_LoadStartupBanks` loads the two banks that are always there, and `func_002CABE8` the one for the room. A room without a bank gets the one for any room. `cSnd_update` steps the loading of each bank once per frame.
2. `cSnd_SeCall_2CB8A0` plays an effect: a bank, a number, a volume and a pan, which are the effect's own if they're -1, and how many frames to wait. It takes one of 64 places, and returns an ID that `cSnd_SeFadeOut` stops the effect with. An effect whose bank isn't there is left out.
3. `cSndSeVoice_Setup` decides whether it plays, and which one. An effect can have others that take its place at random, not one that was played a short while ago, and a pause before it plays again. Some numbers of the first bank are the player's, in the other bank.
4. `cSnd_flushPendingSe` steps the effects once per frame: it starts them, and frees their places when they've ended. Then `func_00375380` steps the driver and `func_00375500` sends its orders.

The title screen plays effects when a logo appears, when an item is selected, confirmed or cancelled, when the screen to load a game opens, and when a level starts.

A restart stops every effect and loads the banks again. If a bank is missing or can't be used, the port goes on without it.

Not in the port are effects that CRI's library plays, sequences, and a place in the world, which needs the camera and the level: every effect sounds as if it's at the listener. `game/title_loop.c` picks the room's bank, in place of the room system.

## Layouts

A layout is a set of pictures, up to four levels in front of or behind the middle. `cIDManager` finds layouts and textures in a [layout file](images.md#layouts), and `cIDBase` shows one:

- `cIDBase_initialize` makes an entry for each picture, which holds its place, size, angle and colour. An entry can follow another one, its parent. `cIDBase_getIDWork` finds an entry by its number, and code such as the title screen's then changes it.
- `cIDBase_move` works out where everything is in this frame, and steps the animations: along a path, in size, in angle, between two colours, and through the parts of a texture.
- `cIDBase_trans` goes through the levels and draws each entry. It starts at the front, because the lists that it puts packets in are drawn from the last one added. A picture is drawn by `func_002C5EA8`, which turns it, and `Gp_draw_polyFT4`, which makes the packet. The packet copies the texture to video memory first, each time it's drawn. All textures use the same place there.

The original moves everything it draws this way by one pixel to the right and down, so the first column and row of a picture as large as the screen stay black.

An entry can also be text, an icon, a window or a set of sprites. The title screen has none of them, so the port leaves those out.

## Debug text

`printf_2E0DA8` prints text at a place on the screen, in one of 8 colours. Six of the game's functions call it, but the original never shows any of it:

- `func_002E0AD8`, which says whether a group's text is hidden, always returns 1.
- Nothing copies the font to video memory, although `FileBuf_init` loads it.
- A frame draws at most 2,049 characters, and nothing sets the count back.

The port adds those three in `game/text.c`: the program's `--debug-text` option, `Game_LoadFont` and `Game_ResetText`. Everything between is the game's code, or follows it:

1. `func_002E0C80` formats the text and cuts it off at the edge of the screen.
2. `func_002E0F18` goes through the characters. For each it calls `func_0015DB30`, which makes a packet that draws a sprite with one character of the font.
3. `func_0031A650` adds the packet to one of 10 lists. Each has two chains, one for the frame that's being made and one for the frame that's being sent.
4. `func_0031A338` links the lists of the next frame into one chain, and `func_0031A538` sends the last frame's. In the port, [libps2host](../libps2host/README.md#graphics) draws it.

Packets and lists hold 4-byte PS2 addresses. `Ps2_AddMemory` gives an address to each part of memory that they point at: the heaps, the packets and the lists. `Ps2_Address` and `Ps2_Pointer` convert.

So far the only text is what the main loop prints itself, five lines about the textures. The textures of the title screen don't count in them, so their figures don't change.

The font's place in video memory is the port's choice, because the original has none.

## What's left out

The startup, the main loop, the sound, the layouts and the title screen call 48 functions that the port doesn't have. `game/outside.c` has an empty version of each, which logs its first call.

| Part | Functions | Why |
|---|---:|---|
| I/O processor and timer | 5 | They restart the PS2's second processor and load its modules, which the port doesn't have |
| Sound effects at a place | 3 | They need the camera and the level. Only `cSndSeVoice_ckHitSet` is called: it says that the place has no sound of its own, as the original does without a level |
| Effects that CRI's library plays | 1 | The archives next to the banks aren't loaded. The title screen has no such effects |
| Kinds of music | 15 | Several tracks at once, music in memory, and music that depends on the place or the fight. Nothing that the port has asks for them |
| Loadable modules | 5 | The memory card's screens are MIPS code that the game loads from the disc |
| Fonts, menus and messages | 15 | They convert and draw text and windows, which only the screens after the title have |
| What the title screen leads to | 4 | The screen to load a game, the options, the first level, and the progress of a new game |

The restart also skips what the original does for those parts, and the loop skips four functions for debugging and screenshots.

## How a file is loaded

1. `func_001FF858` loads `_DATA.AFS` as partition 0 and reads `GODHAND.FST`, the list of the files in it.
2. `cDvd_ReadAlloc` finds the file's number by its path (`func_001FFA68`), takes a buffer from a heap and adds a job to the queue.
3. `cDvd_step` starts the waiting job with the highest priority. It opens the file with `func_00323918`, the CRI function the port has a [stand-in](stand-ins.md) for, and reads it.
4. The next call finds the read finished, closes the file, shrinks the buffer to the file's size and starts the next job.

Things to know when calling it:

- The list's file sizes are rounded up, usually to 64 bytes. A size is 24 bits in units of 16 bytes, so a file of 256 MB or more doesn't fit. The game has one, whose size is 0 there, and it can't be loaded this way.
- A file has to fit in a heap. The largest movies don't, but the game doesn't load [movies](movies.md) this way.
- The queue has 32 places. When all are taken, the next request reads everything that's waiting before it returns.
- A request for a file that isn't in the list returns 0. So does one whose file can't be opened, but the caller's buffer is allocated then.

## How it's built

A file of the decompilation usually holds unrelated functions, which call code that the port can't build yet. `scripts/decomp_functions.py` writes copies to the build folder that hold only the functions listed in `chain-yanker/decomp-functions.txt`, and in `decomp-library-functions.txt` for Sony's libraries. The decompilation itself is never changed.

- **Declarations.** The decompilation calls some functions without declaring them, and C then assumes they return an `int`. `game/decomp.h` in `chain-yanker` declares them, and is included ahead of every copy. Headers in `ps2/include/replacements` [correct wrong types](stand-ins.md#corrected-declarations).
- **Edits.** `chain-yanker/decomp-fixes.json` lists small edits to the copies, with the reason for each, for code that is only right when a pointer is 4 bytes. An edit has to match exactly once, so the build stops if the decompilation changes that code.
- **Struct checks.** The decompilation checks the size and offsets of its structs. The copies leave the checks out, because pointers make the structs larger.
- **Errors.** Converting a pointer to a 32-bit integer or back, or calling a function without a declaration, is an error in the copies. That finds most code that would lose half of a pointer.

An update of the decompilation that renames or moves one of these functions, or changes edited code, also stops the build until the lists are updated.

## Where the functions come from

| | Startup, loop and tasks | Loading files | Pads | Debug text | Screen and fades | Layouts | Music | Effects | Movies |
|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|
| The decompilation's code, unchanged | 38 | 16 | 16 | 12 | 4 | 26 | 49 | 78 | 14 |
| The decompilation's code, with edits | 24 | 8 | 10 | 8 | 6 | 16 | 21 | 37 | 15 |
| Written for the port: no matching C code | 4 | 2 | 3 | 4 | 16 | 10 | 2 | 7 | 6 |
| Written for the port: the matching code depends on the PS2's memory layout or hardware | 1 | 9 | 0 | 2 | 4 | 0 | 3 | 6 | 0 |
| Written for the port: the matching code also does something the port doesn't have | 0 | 0 | 0 | 0 | 0 | 0 | 5 | 1 | 0 |
| Written for the port: the matching code's file doesn't build | 0 | 0 | 1 | 1 | 1 | 1 | 0 | 0 | 0 |
| Written for the port: C library | 0 | 4 | 0 | 1 | 0 | 1 | 0 | 2 | 1 |
| Written for the port: a switch in place of a fixed answer | 0 | 0 | 0 | 1 | 0 | 0 | 0 | 0 | 0 |
| Written for the port: reads a table from the player's copy | 0 | 0 | 0 | 0 | 0 | 0 | 0 | 2 | 0 |

The title screen's own code isn't in this table, because the decompilation has none of it.

The 62 functions in the first two rows of the first column are 8,192 bytes on the PS2, and the 26 for the pads are 5,880. A function counts as edited when an edit changes its own lines, not only the declarations or macros above it. Some of the unchanged ones are only right because the port corrects a declaration or a header that they use.

**No matching C code:** `func_0030AC40` (the main loop), `func_0030B090` (ask for a restart), `func_0030B420` (stop everything for a restart), `func_0030F518` (a random number from 0 to 1), `func_001FF858` (load the file table), `func_00201290` (start the next job), `func_0031B560` (convert a pad's data), `capVu0Atan2` (the angle of a vector), `Adjust_theta` (bring an angle into a half turn either way), `func_0015DB30` (queue a sprite), `func_0015E510` and `func_0015E8B8` (make the packets that copy an image and its palette) and `func_0030D258` (clear the video memory). For the screen, they are `func_0030B870` (make the packet that copies the picture), `func_0030CB30` (the display's registers), `func_0030CF10` (describe the textures that effects draw into), and in Sony's library `sceGsSetDefDispEnv`, `sceGsSetHalfOffset` and `func_003960D0`. For the fades, they are all of `classFADE` (`func_003077B0`, `func_003077E8`, `func_00307878`, `func_00307388` and the four with names), `func_0015C928` and `Gp_draw_poly4`. For the layouts, they are `cIDBase_getIDWork` (find an entry), `func_002ACF30` (give back entries), `cIDBase_transTex`, `func_002C5EA8` and `Gp_draw_polyFT4` (draw a picture), `func_002ABDC0` (go through the parts of a texture), `func_002AC6E0` and `func_002AC878` (follow a curved or a straight path), and `capVu0Sin` and `capVu0Cos`. For the music, they are `func_002CAF28` (the volumes under a menu) and `cSnd_BgmControl` (step every node). For the effects, they are `cSndMemHeap_Alloc` (take a part of the sound processor's memory), `func_002CABE8` (load the room's bank), `cSndSeVoice_Setup` (choose the effect that plays), `func_00377FA0` (a random number), `SdeVmngOpenForIss` (find a voice for an effect), and `func_003781F8` and `func_00378398` (the volume and the pitch for a distance). For the movies, they are `func_002B5028` (fill the lists), `func_002D3C78` (set up a track), `func_002B4A50` and `func_002D3750` (go on with all movies, and with one), and `func_002D45B0` and `func_002D4340` (make the packet, and queue it). They follow the original's behaviour. `Gp_draw_polyFT4` can also draw in the world, which needs the camera, so the port has the part for the screen. `capVu0Sin` and `capVu0Cos` use the C library instead of the original's polynomials. `capVu0Atan2` uses the C library instead of the original's polynomial, and the results differ by less than 0.000001.

**File doesn't build:** `GetField_110C_2019F8` returns one field of the read queue, `GetD003F8560_395388` the state of Sony's graphics library, `Tramp_func_0015B0C0_0015B0A0` only calls another function, and `cCoreSave_getGameDifficulty` returns the level that was chosen last. The files they're in redefine standard types.

**Depends on the PS2's memory layout or hardware:**

| Function | Why |
|---|---|
| `InitSlotTable_1FF800`, `LoadAndWaitReady_1FFBF0`, `AllocSlotEntry_1FFC60` | Hold a file handle or a path in an `int` |
| `FindEntryValue_1FF9C0` | Holds pointers in `int`s, and calls the lookup without the path, which happens to still be in the right register |
| `FreeObjectSlot_2018F0`, `func_002018D0`, `func_00201250` | Read the queue's fields by their offsets on the PS2 |
| `func_002A9648` | Reads a memory block's header by its offsets on the PS2 |
| `func_0030ECF8` | Puts the heaps at fixed PS2 addresses |
| `__do_global_ctors` | Calls the functions in a table of PS2 addresses. The port's calls the constructors of the objects it has |
| `sceGsResetGraph`, `sceGsPutDispEnv`, `sceGsPutDrawEnv`, `sceDmaSend` | Write to the registers of the graphics chip and the DMA controller |
| `func_0031A538` | Writes to the DMA controller's registers |
| `cSnd_GetBgmData`, `func_002D2DB0`, `cSnd_FindBgmNode` | Find a table or a node by its size on the PS2, or keep its address in an `int` |
| `Forward2D2F78_2D3020`, `func_002D30E0`, `BankTable_isKeyFree` | Queue copies to the second processor and wait for them. The port copies at once |
| `sndDrv_start`, `func_003758E8`, `func_00375500` | Start the sound module on the second processor and send it orders |
| `printf_2E0DA8` | Finds its arguments by where the PS2's compiler puts them |

`LoadAndWaitReady_1FFBF0` and `AllocSlotEntry_1FFC60` are part of the port's `func_001FF858`.

**Also does something the port doesn't have:** `func_002C9D20`, `func_002C9F58`, `func_002CA040`, `cSnd_update` and `cSnd_LoadStartupBanks` also handle the PS2's second processor and other kinds of music. `func_00375380` also steps sequences and sound that's streamed from the disc.

**Reads a table from the player's copy:** `cSeData_MakeFileName` (the names of the banks) and `func_003780F8` (how loud each side is for an angle).

**C library:** `func_003A52F0`, `func_003A57C4`, `func_003A5678`, `func_003A9470`, `func_003A6C58`, `func_003A7AE8`, `func_003A5BD8`, `func_003A54D8` and `func_003A5DA0` are `memset`, `strcpy`, `strcmp`, `strtok`, `sprintf`, the part of `sprintf` that takes a list of arguments, `strncmp`, `strchr` and `strncpy`. The two for `sprintf` stop at the end of the text's buffer.

## What 8-byte pointers break

- **Compiler errors don't find most problems.** Of the 62 functions from the decompilation that start the game, run its loop and run its tasks, 36 were wrong with 8-byte pointers. The compiler pointed at the cause in 7. The other 29 compiled without a word about it:

  | Cause | Functions |
  |---|---:|
  | A field's offset or a struct's size is a number, in the function or in a header's macro | 28 |
  | A header has a pointer as an `int` | 1 |

  The code that loads files had 5 more. Reading each function next to its structs found all of these. Two of the 28 also cut a task's argument to 32 bits, which only showed when the tests ran with a sanitizer. A text search for such numbers finds 20 of the 28. It misses the ones in headers, in lengths passed to `memset` and in structs that a file declares for itself.
- **The task manager is the worst case.** It was wrong in 26 of its 30 functions, because its code rarely uses the names of a task's fields. In the startup and the loop it was 10 of 32.
- **The pads had less of it.** What a pad sends holds no pointers, so its fixed offsets still work. Of the 26 functions, 8 were wrong. The compiler said nothing about 5: 2 read a field of the game work that comes after a pointer, and `cPadVib_setSeq`, `cPadVib_stopSeq` and `func_002BDD90` find a sequence's pointers by their offsets on the PS2. It pointed at 2 that hold a pointer in an `int`. In `func_002BDBD0` it pointed at one mistake and missed another.
- **The debug text broke where packets are made.** Of its 20 functions, 9 were wrong, because they keep a packet's address in an `int` or read one as a pointer. The compiler pointed at 6. The other 3 compiled without a word: `func_0031A300`, `func_0031A650` and `InitAllocBuffer_14FE08`. In `func_0014FE78` it pointed at one mistake and missed another. The functions that only draw text needed no edit.
- **The screen's registers have no pointers in them.** Of the 10 functions for the screen and the fades, only `func_0031A600` was wrong: it takes the address of a packet as an `int`. The compiler said nothing, because the function that it passes it to is declared with `int`s as well. The other edits have other reasons: assembly for the PS2, a 128-bit type, a missing declaration, and a symbol that is part of the game work here.
- **The layouts mix all of these.** Of the 42 functions, 22 were wrong, because an entry holds 8 pointers and most of the code reads entries by their offsets. The compiler pointed at 10 of them. The other 12 compiled without a word, most of them the animations, which declare an entry for themselves with 4-byte fields. One of the 10 has nothing to do with pointers: `Curve_sample` leaves out two arguments that are still in their registers on the PS2.
- **The music keeps addresses in two ways.** Of its 70 functions, 20 were wrong. The compiler pointed at 13, which pass a node or a table as an `int`. The other 7 compiled without a word: `cBgmData_Reset` clears a record by its size on the PS2, `cSnd_GetBgmAttr` reads a field by its offset, `cSndBgmNode_Start` gets a table from a field that the header has as an `int`, and `func_00373BA8`, `func_00373D90`, `func_00373F78` and `func_00373FC8` treat the player's handle as a pointer. The layer below the nodes reads everything by its offsets, so its fields stay 4 bytes and hold PS2 addresses.
- **The effects keep addresses where the disc has offsets.** A bank's offsets become addresses once it's loaded, and the driver's tables hold addresses in 4 bytes. Of the 115 functions, 36 were wrong. The compiler pointed at the cause in 27, which turn an address into an `int` or back, or get a pointer from a function that the file doesn't declare. It missed the cause in the other 9: `func_002CBD10`, `func_002CBF78`, `func_002CF298`, `cSndSeVoice_Update`, `cSeData_HeapFree`, `SdeVmngClose` and `UpdateEntryVolume_3751B8` read fields or records by their offsets on the PS2, `cSnd_GetSeData` finds a bank by the size of a struct that doesn't grow with it, and `cSif_allocAndForward` stores a 4-byte address as a pointer. In `cSeData_Release` and `cSnd_SeIsLoaded` it pointed at one mistake and missed another.
- **The movies keep a player's address in an `int`.** Of their 29 functions, 16 were wrong. The compiler pointed at the cause in 8, and in 4 of those it missed another mistake. The other 8 compiled without a word: `func_002B4FE8`, `func_002B4BC0`, `func_002D36E8` and `func_002D42B0` find fields by their offsets on the PS2, `ResHolder_release` clears a record by its size there, `func_002B5AE8` clears a pair of pointers as two `int`s, and `func_002B48A0` and `func_002B48C8`, which CRI's library calls for memory, take a pointer as an `int`.
- **Arguments that only the PS2 passes.** `cSeData_HeapAlloc`, `cSeData_HeapFree`, `cSnd_SeLoadNo` and `func_002BDBD0` leave out an argument that is still in its register. `func_00373F38` and `func_00373D90` leave out an argument that is still in its register, and `cSndBgmNode_FadeIn` and `cSndBgmNode_FadeOut` pass theirs in another order than `func_003735E0` declares. The edits to the copies put them right.
- **A `long` is 64 bits on the PS2.** It's the same on macOS and Linux, but only 32 on Windows, so the copies use `long long`.
- **Words with two names.** The decompilation reaches some fields of the game work through symbols of their own, such as `D_00747A24` for its flags. `game/game_work.h` turns those names into the fields.
- **Structs that hold only the game's own data can grow.** `cDvd`, its jobs and the heap's block header have 8-byte pointers, and the decompilation's code works on them unchanged as long as it uses the fields' names and `sizeof`.
- **Structs that are loaded from the disc can't.** An entry in `GODHAND.FST` is 12 bytes, and the game writes addresses over its offsets. The port converts each entry to a 24-byte one when it loads the file, and checks every offset.
- **The heaps need more room,** because the structs in them grow. The port makes each twice as large as on the PS2.

`tests/game_effects_test.cpp`, `tests/game_files_test.cpp`, `tests/game_loop_test.cpp`, `tests/game_movie_test.cpp`, `tests/game_music_test.cpp`, `tests/game_screen_test.cpp`, `tests/game_text_test.cpp` and `tests/title_test.cpp` check all of this on small made-up games, without a window. Their file names and tables are made up too. `tests/game_pad_test.cpp` checks the pads with a simulated gamepad. The tests also run with the compiler's [run-time checks](BUILDING.md#run-time-checks), which find some of the errors above.
