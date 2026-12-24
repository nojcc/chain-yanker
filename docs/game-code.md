# Game code

The port builds the game's own code from the decompilation where it can. So far that's:

- the code that starts the game, up to the title screen
- the main loop
- the task manager, which runs the game's tasks, each in its own thread
- the pads, from what the hardware sends to the buttons and directions that the game asks for
- the code that finds a file by its name and loads it: the file table, the read queue `cDvd`, and the heaps `cHeap` that its buffers come from

`game/game.h` in `chain-yanker` is how the program runs it: `Game_Start` once, then `Game_RunFrame` until the player quits. Nothing is played yet, and the only thing shown is the [debug font](images.md).

## From start to the title screen

1. `func_0030B298` sets up the heaps, the random numbers and the game work, loads the file table, and registers the handler for the vertical blank. `func_0030B698` sets up two task managers, one for the game and one for its scripts.
2. `func_0030B728` clears the player's progress and starts the task `func_0030D358` in slot 3.
3. That task loads the system's file and the language's, then starts `cMc_taskBody` in slot 2, for the memory card.
4. That one turns into `func_0030DA08`, which plays the first movie. Then it starts `func_002A5998`, the task that runs the title screen and the rest of the game, in slot 0, and `func_0030D5C8` in slot 3.
5. `func_0030D5C8` loads a file of effects, the objects that are always in memory and the player's files, then ends.

The port has all of these but `func_002A5998`. Its version of that task only waits, one frame at a time.

## The game's data

The game's code uses tables and names that are part of its executable: which files to load, which objects are always in memory, which buttons mean what. None of them are in this repository. `Game_LoadData`, in `game/data.c`, reads them from the player's `SLUS_215.03` before anything else runs, by their addresses in the PS2's memory. `game/data.h` lists them.

It checks what it reads, and the program quits with a message if something isn't where it should be, as in another version of the game. Function names, addresses and the constants inside a function are part of the code, and the port has those.

## A frame

`func_0030AC40` is the main loop on the PS2, where it never returns. The port splits it into `Game_Start` and `Game_RunFrame`, so that the program can handle its window between frames. Each frame:

1. waits until 2 vertical blanks have passed since the last frame, so the game runs at 29.97 frames a second. The game can ask for 1, which gives 59.94.
2. restarts the game if that was asked for. Holding L1, L2, R1, R2, Start and Select asks for it, but only when a flag allows it. The loop clears that flag at the start of every frame, so nothing the port has can ask.
3. reads the pads.
4. runs each task that isn't asleep, in the order of their slots.
5. steps the read queue.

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

## What's left out

The startup and the main loop call 40 functions that the port doesn't have. `game/outside.c` has an empty version of each, which logs its first call.

| Part | Functions | Why |
|---|---:|---|
| Graphics | 11 | They set up the PS2's display, clear its memory, and build and send its drawing packets. Nothing can draw them yet |
| I/O processor and timer | 5 | They restart the PS2's second processor and load its modules, which the port doesn't have |
| Vibration sequences | 1 | Nothing that the port has starts one |
| Sound | 3 | They drive the sound modules on the second processor |
| Movies | 6 | They need a video player. A movie is over as soon as it starts |
| Loadable modules | 5 | The memory card's screens are MIPS code that the game loads from the disc |
| Fonts, menus and messages | 8 | They convert data for the graphics, and only the title screen and later use it |
| The game itself, `func_002A5998` | 1 | It leads to nearly everything else: the title screen, the menus and the levels |

The restart also skips what the original does for those parts, and the loop skips four functions for debugging and screenshots, and one that sets a buffer's address for the graphics.

## How a file is loaded

1. `func_001FF858` loads `_DATA.AFS` as partition 0 and reads `GODHAND.FST`, the list of the files in it.
2. `cDvd_ReadAlloc` finds the file's number by its path (`func_001FFA68`), takes a buffer from a heap and adds a job to the queue.
3. `cDvd_step` starts the waiting job with the highest priority. It opens the file with `func_00323918`, the CRI function the port has a [stand-in](stand-ins.md) for, and reads it.
4. The next call finds the read finished, closes the file, shrinks the buffer to the file's size and starts the next job.

Things to know when calling it:

- The list's file sizes are rounded up, usually to 64 bytes. A size is 24 bits in units of 16 bytes, so a file of 256 MB or more doesn't fit. The game has one, whose size is 0 there, and it can't be loaded this way.
- A file has to fit in a heap. The largest movies don't.
- The queue has 32 places. When all are taken, the next request reads everything that's waiting before it returns.
- A request for a file that isn't in the list returns 0. So does one whose file can't be opened, but the caller's buffer is allocated then.

## How it's built

A file of the decompilation usually holds unrelated functions, which call code that the port can't build yet. `scripts/decomp_functions.py` writes copies to the build folder that hold only the functions listed in `chain-yanker/decomp-functions.txt`. The decompilation itself is never changed.

- **Declarations.** The decompilation calls some functions without declaring them, and C then assumes they return an `int`. `game/decomp.h` in `chain-yanker` declares them, and is included ahead of every copy. Headers in `ps2/include/replacements` [correct wrong types](stand-ins.md#corrected-declarations).
- **Edits.** `chain-yanker/decomp-fixes.json` lists small edits to the copies, with the reason for each, for code that is only right when a pointer is 4 bytes. An edit has to match exactly once, so the build stops if the decompilation changes that code.
- **Struct checks.** The decompilation checks the size and offsets of its structs. The copies leave the checks out, because pointers make the structs larger.
- **Errors.** Converting a pointer to a 32-bit integer or back, or calling a function without a declaration, is an error in the copies. That finds most code that would lose half of a pointer.

An update of the decompilation that renames or moves one of these functions, or changes edited code, also stops the build until the lists are updated.

## Where the functions come from

| | Startup, loop and tasks | Loading files | Pads |
|---|---:|---:|---:|
| The decompilation's code, unchanged | 28 | 15 | 12 |
| The decompilation's code, with edits | 34 | 9 | 3 |
| Written for the port: no matching C code | 4 | 2 | 3 |
| Written for the port: the matching code depends on the PS2's memory layout | 1 | 9 | 0 |
| Written for the port: the matching code's file doesn't build | 0 | 0 | 1 |
| Written for the port: C library | 0 | 4 | 0 |

The 62 functions in the first two rows of the first column are 8,192 bytes on the PS2, and the 15 for the pads are 4,456. Five of the 28 unchanged ones are only right because the port corrects a header they use.

**No matching C code:** `func_0030AC40` (the main loop), `func_0030B090` (ask for a restart), `func_0030B420` (stop everything for a restart), `func_0030F518` (a random number from 0 to 1), `func_001FF858` (load the file table), `func_00201290` (start the next job), `func_0031B560` (convert a pad's data), `capVu0Atan2` (the angle of a vector) and `Adjust_theta` (bring an angle into a half turn either way). They follow the original's behaviour. `capVu0Atan2` uses the C library instead of the original's polynomial, and the results differ by less than 0.000001.

**File doesn't build:** `GetField_110C_2019F8` returns one field of the read queue. The file it's in redefines standard types.

**Depends on the PS2's memory layout:**

| Function | Why |
|---|---|
| `InitSlotTable_1FF800`, `LoadAndWaitReady_1FFBF0`, `AllocSlotEntry_1FFC60` | Hold a file handle or a path in an `int` |
| `FindEntryValue_1FF9C0` | Holds pointers in `int`s, and calls the lookup without the path, which happens to still be in the right register |
| `FreeObjectSlot_2018F0`, `func_002018D0`, `func_00201250` | Read the queue's fields by their offsets on the PS2 |
| `func_002A9648` | Reads a memory block's header by its offsets on the PS2 |
| `func_0030ECF8` | Puts the heaps at fixed PS2 addresses |
| `__do_global_ctors` | Calls the functions in a table of PS2 addresses. The port's calls the constructors of the objects it has |

`LoadAndWaitReady_1FFBF0` and `AllocSlotEntry_1FFC60` are part of the port's `func_001FF858`.

**C library:** `func_003A52F0`, `func_003A57C4`, `func_003A5678` and `func_003A9470` are `memset`, `strcpy`, `strcmp` and `strtok`.

## What 8-byte pointers break

- **Compiler errors don't find most problems.** Of the 62 functions from the decompilation that start the game, run its loop and run its tasks, 36 were wrong with 8-byte pointers. The compiler pointed at the cause in 7. The other 29 compiled without a word about it:

  | Cause | Functions |
  |---|---:|
  | A field's offset or a struct's size is a number, in the function or in a header's macro | 28 |
  | A header has a pointer as an `int` | 1 |

  The code that loads files had 5 more. Reading each function next to its structs found all of these. Two of the 28 also cut a task's argument to 32 bits, which only showed when the tests ran with a sanitizer. A text search for such numbers finds 20 of the 28. It misses the ones in headers, in lengths passed to `memset` and in structs that a file declares for itself.
- **The task manager is the worst case.** It was wrong in 26 of its 30 functions, because its code rarely uses the names of a task's fields. In the startup and the loop it was 10 of 32.
- **The pads had less of it.** Their data holds no pointers, so its fixed offsets still work. Of the 15 functions, 2 were wrong without a word from the compiler: both read a field of the game work that comes after a pointer. It pointed at 1 more, which holds a pointer in an `int`.
- **A `long` is 64 bits on the PS2.** It's the same on macOS and Linux, but only 32 on Windows, so the copies use `long long`.
- **Words with two names.** The decompilation reaches some fields of the game work through symbols of their own, such as `D_00747A24` for its flags. `game/game_work.h` turns those names into the fields.
- **Structs that hold only the game's own data can grow.** `cDvd`, its jobs and the heap's block header have 8-byte pointers, and the decompilation's code works on them unchanged as long as it uses the fields' names and `sizeof`.
- **Structs that are loaded from the disc can't.** An entry in `GODHAND.FST` is 12 bytes, and the game writes addresses over its offsets. The port converts each entry to a 24-byte one when it loads the file, and checks every offset.
- **The heaps need more room,** because the structs in them grow. The port makes each twice as large as on the PS2.

`tests/game_files_test.cpp` and `tests/game_loop_test.cpp` check all of this on small made-up games, without a window. Their file names and tables are made up too. `tests/game_pad_test.cpp` checks the pads with a simulated gamepad. The tests also run with the compiler's [run-time checks](BUILDING.md#run-time-checks), which find some of the errors above.
