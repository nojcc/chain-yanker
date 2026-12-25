# PS2 stand-ins

The game calls 217 functions from the PS2's own libraries, listed in [platform-calls.md](platform-calls.md). `chain-yanker/bindings` has a stand-in for each, in one source file and one header per library. Game code calls them by their own names, and they adapt what it asks to [libps2host](../libps2host/README.md), which knows nothing of the game.

The VU0 math functions do the real calculations, the pad, memory card, thread and vertical blank functions work, and the 12 CRI functions that read files read the player's copy of the game. Two more CRI functions unscramble and play music, 16 play movies, and the sound layer above the `Sde*` driver plays music with the game's own code. The `Sde*` driver plays sound effects. The others do nothing yet: they return a fixed value, and the library records how often each was called and with which arguments. `--list-calls` prints that record when the program quits, and `--strict` stops it at the first such call.

[Game code](game-code.md) lists what's built into the program so far. The sound test menu's functions have no stand-ins, because the port leaves the menu out.

## Signatures

<!-- begin summary -->
| Library | Stand-ins | Confirmed | Corrected | Unconfirmed: from source files | Unconfirmed: declared nowhere |
|---|---:|---:|---:|---:|---:|
| vu0 | 26 | 15 | 0 | 11 | 0 |
| cri | 56 | 4 | 1 | 51 | 0 |
| sound-layer | 24 | 1 | 0 | 23 | 0 |
| sde | 22 | 11 | 0 | 11 | 0 |
| graphics | 18 | 3 | 0 | 13 | 2 |
| pad | 11 | 11 | 0 | 0 | 0 |
| files | 11 | 0 | 0 | 9 | 2 |
| sif | 13 | 1 | 0 | 11 | 1 |
| kernel | 19 | 4 | 0 | 15 | 0 |
| memcard | 17 | 0 | 0 | 0 | 17 |
| **Total** | **217** | **50** | **1** | **144** | **22** |
<!-- end summary -->

- **Confirmed**: a header in the decompilation declares the function, and the stand-in's signature is the same.
- **Corrected**: a header declares the function with a type that is wrong in a 64-bit build. The port declares it correctly instead. See [Corrected declarations](#corrected-declarations).
- **Unconfirmed**: no header does. The stand-in is marked `PS2_UNCONFIRMED`, and its parameters or return type may be wrong.
  - **From source files**: the decompilation's `.c` or `.cc` files define or declare the function. Where they disagree, the definition wins, except for the values under [Pointers](#pointers).
  - **Declared nowhere**: the signature comes from the public documentation of the open-source PS2SDK for the memory card, or from the registers the function reads.

[stand-ins.csv](stand-ins.csv) has every signature, and whether the function works yet. The build makes the list that the program gives to the library from it.

`scripts/stand_ins.py` checks that every function the port needs has exactly one stand-in, that confirmed signatures match the decompilation's headers, that unconfirmed ones are marked and agree with its source files, and that `pointers.csv` lists every pointer in an unconfirmed or corrected signature. It fails if a signature stops matching. If the decompilation only renames a function or adds a header for it, the script prints a note.

Some functions have a different name in the decompilation's code than in the list. Their headers define the listed name as a macro, so `sceOpen` compiles to `func_003B4220`, the name game code calls.

## Pointers

A pointer and an `int` are both 4 bytes on the PS2, so the decompilation can call a pointer `int` and still match. In a 64-bit build, that loses half the address. Every parameter and result of the functions in this document was therefore traced through the retail code: whether it's used as an address, what callers pass, and what they do with the result. [pointers.csv](pointers.csv) lists every pointer found, with the evidence and one of these levels:

- **Certain**: the retail code uses the value as an address, or a caller passes one.
- **Likely**: other evidence points to an address, but nothing in the retail code proves it.
- **Unsettled**: the evidence doesn't decide it. These are declared as pointers, which can hold an `int` too.

The decompilation's code disagrees with these, or with itself:

<!-- begin changed -->
| Function or struct | Value | Is | Confidence | Evidence |
|---|---|---|---|---|
| `func_00322A68` | parameter 4 | pointer | certain | Dereferenced |
| `func_00322AF8` | parameter 2 | pointer | certain | Dereferenced |
| `func_00322AF8` | parameter 4 | pointer | certain | Dereferenced |
| `func_00323618` | result | pointer | certain | Callers dereference it |
| `func_00323618` | parameter 1 | pointer | certain | Callers pass an address |
| `func_00323918` | result | pointer | certain | Callers dereference it |
| `func_00323E80` | parameter 1 | pointer | certain | Dereferenced |
| `func_00323E80` | parameter 3 | pointer | certain | Callers pass a buffer they allocated |
| `func_00324258` | parameter 1 | pointer | certain | Dereferenced |
| `func_003243C8` | parameter 1 | pointer | certain | Dereferenced |
| `Forward3428A0_342870` | result | pointer | likely | The new audio handle, which a callback creates; the game ignores it |
| `Forward3428A0_342870` | parameter 1 | pointer | certain | Dereferenced |
| `Forward3428A0_342870` | parameter 2 | pointer | certain | Callers pass a buffer they allocated |
| `Forward342910_342888` | parameter 1 | pointer | certain | Dereferenced |
| `func_00343E28` | result | pointer | certain | The player handle, which other functions dereference |
| `Forward3443E0_3443C8` | parameter 1 | pointer | certain | Dereferenced |
| `mwPlyRelFrm` | parameter 1 | pointer | certain | Dereferenced |
| `Forward345EE0_345EC8` | parameter 1 | pointer | certain | Dereferenced |
| `mwPlyStartAfs` | parameter 1 | pointer | certain | Dereferenced |
| `Forward325F20_3466A8` | parameter 1 | pointer | certain | Callers pass an object, which the function ignores |
| `Forward347218_3471F0` | parameter 1 | pointer | certain | Dereferenced |
| `func_003498E8` | parameter 2 | pointer | certain | Dereferenced |
| `func_003498E8` | parameter 3 | pointer | certain | The output image, which the caller also copies to |
| `Forward349988_349960` | parameter 1 | pointer | certain | Dereferenced |
| `Forward349988_349960` | parameter 2 | pointer | certain | Dereferenced |
| `Forward349988_349960` | parameter 3 | pointer | certain | The output image, which the caller also copies to |
| `func_00375050` | parameter 1 | integer | certain | A sound ID, made by counting up |
| `SdeIssStatusGetBySndId` | parameter 1 | integer | certain | A sound ID, made by counting up |
| `sceGsSyncVCallback` | result | pointer | certain | Returns the callback that was set before |
| `sceSifAllocIopHeap` | result | IOP address | certain | An address in IOP memory |
| `func_003B5E50` | parameter 3 | pointer | certain | Dereferenced |
| `sceSifLoadModule` | parameter 3 | pointer | certain | Dereferenced |
| `func_003B6820` | parameter 1 | integer | certain | The exit status, passed to the kernel |
| `cDvdJob` | align | pointer | certain | Both functions that set it store the heap; the job's end passes it to the heap's shrink function |
| `cDvd_ReadToBuffer` | parameter 3 | pointer | certain | Stored in the job as its buffer |
| `cTaskWork` | unk10 | pointer | certain | Holds what _MemoryAlloc returned to func_002D5790; func_002D5918 passes it to CreateThread as the stack |
| `cTaskWork` | arg | pointer | certain | Holds the void * that cScenario_taskExec passes to func_002D5580 |
| `cTaskWork` | unk20 | struct | certain | Passed to CreateThread; func_002D5918 stores the addresses of the thread's function, stack and data in it |
| `TexUpBlock` | data | PS2 address | certain | 4 bytes in the texture file; func_0015DDF8 turns the offset in it into an address |
| `cSndBgmNode` | data | pointer | certain | Holds what cSnd_GetBgmData returned to cSndBgmNode_Setup, the address of one of the two cBgmData |
| `cSnd` | unk40 | pointer | certain | Holds the address of bgmData; cSnd_GetBgmData adds an index times the size of a cBgmData to it |
| `SndStream` | handle | integer | certain | Holds what func_00329438 and func_003297A8 return, a number in the port |
| `SndStream` | buf | integer | certain | Holds the PS2 address of what func_0031C8E0 returned; the sound layer reads the fields after it by their offsets on the PS2 |
| `SeqNode` | parent | integer | certain | Holds the PS2 address of the SeqLink that func_0037BF10 found for it; the sound driver reads the fields after it by their offsets on the PS2 |
| `SeqLink` | node | integer | certain | Holds the PS2 address of the SeqNode that func_0037BF10 found for it; the sound driver reads the fields after it by their offsets on the PS2 |
| `cSnd` | seEntry | pointer | certain | Holds the address of seTable; cSnd_GetSeData adds an index times the size of a cSeData to it |
| `cSnd` | seTable | struct | certain | CSnd_GetSeData gives an entry to cSeData_Release and cSeData_Update; those keep pointers to the bank and its heap in it |
| `cMovieTrack` | handle | pointer | certain | Holds what func_00343E28 returned to func_002D3D88, the address of the player, and goes to CRI's functions as that |
| `cMovieAlloc` | heap | pointer | certain | Func_002B5AF8 stores the heap that a block came from; FreeEntrySlot_2B5BB8 passes it to the heap's free function |
<!-- end changed -->

These are unsettled:

<!-- begin unsettled -->
| Function or struct | Value | Is | Confidence | Evidence |
|---|---|---|---|---|
| `func_00322AF8` | parameter 3 | pointer | unsettled | Handed on to the file device; the game passes 0 |
| `func_00323618` | parameter 2 | pointer | unsettled | Handed on to the file device; the game passes 0 |
| `Forward325C98_325DC0` | parameter 1 | pointer | unsettled | Handed to a callback that nothing sets directly; the game passes 0 |
<!-- end unsettled -->

An IOP address points into the memory of the PS2's I/O processor, not the port's own memory, so it must never be dereferenced.

Game code still declares many of these functions with `int`, or doesn't declare them at all, which C treats as returning `int`. That has to change too when the code is built.

Two functions also had missing parameters: `Obj3260_Tramp_00336E88_D148` takes two integers and `Obj3290_Tramp_003313F0_9278` takes one. Both only pass them on, so their definitions in the decompilation leave them out.

## Corrected declarations

When the evidence proves that a header in the decompilation declares a function with the wrong type for a 64-bit build, the port overrides that declaration. The decompilation isn't changed.

1. `docs/pointers.csv` lists the wrong value, with the evidence. Its confidence must be certain.
2. A header of the same name in `chain-yanker/ps2/include/replacements` hides the original declaration, includes the rest of the original header, and declares the function again. Game code gets it through the include path, as it does the port's [`vu0.h` and `fpu.h`](vu0.md).

A header can also take the original's place completely, which it has to do to correct a struct. It then declares everything the original does. `pointers.csv` lists a corrected struct field under the struct's name and the field's.

`scripts/stand_ins.py` checks that a correction changes only values proven in `pointers.csv`, that including the header gives the corrected declaration and not the original, and that the stand-in has the same signature. If the decompilation fixes its header, the script prints a note that the correction can go.

| Header | Name | Correction |
|---|---|---|
| `godhand/menuCtl.h` | `func_00323918` | Returns a file handle, a pointer, instead of an `int` |
| `godhand/cDvd.h` | `cDvd_ReadToBuffer` | Takes its buffer as a pointer instead of an `unsigned int` |
| `godhand/cDvd.h` | `cDvdJob.align` | Holds a pointer, the heap that the buffer came from, instead of an `int` |
| `godhand/cTaskWork.h` | `cTaskWork.arg` | Holds a pointer, the task's argument, instead of an `int` |
| `godhand/cTaskWork.h` | `cTaskWork.unk10` | Holds a pointer, the thread's stack, instead of 4 unknown bytes |
| `godhand/cTaskWork.h` | `cTaskWork.unk20` | Holds the thread's parameters, of which three are pointers, instead of 0x30 unknown bytes |

`godhand/cTaskManager.h`, `godhand/gameWork.h` and `godhand/PadRec.h` only correct macros: the size of a task, and ones that put an address in an `int`.

This reaches only code that includes the header. The two files outside the sound test menu that call `func_00323918`, `cod/001ff540.c` and `cod/001aa478.c`, don't declare it at all. [Game code](game-code.md) that the port builds gets the declaration from a header that's included ahead of every file.

## VU0 math

17 of the 26 `sceVu0*` functions are the decompilation's own code, built through the port's [VU0 headers](vu0.md). `chain-yanker/decomp-sources.txt` lists the files. The decompilation has no matching C code for the other 9, so the port has its own in `bindings/vu0.c`:

- `sceVu0MulMatrix`, `sceVu0TransposeMatrix`, `sceVu0InversMatrix`, `sceVu0CopyVector` and `func_0030A548` (copy a matrix) do the same operations as the original.
- `func_0030A650`, `func_0030A700` and `sceVu0RotMatrixY` (rotate about z, x and y) use the original's method, a short polynomial, with coefficients worked out for the port. Results differ from the original's in the last digits: by up to 0.0000002 for the cosine, and up to 0.0006 for the sine of an angle close to 0 or a half turn, where the method itself is that inaccurate.
- `func_0030ABD8` resets VU0 and its data path. The port has nothing to reset, so it does nothing.

The port also has its own `sceVu0TransMatrix`, which the decompilation's `sceVu0CameraMatrix` calls.

`tests/vu0_math_test.cpp` checks all of them against values worked out by hand.

## What they return

The values describe a console with nothing attached or loaded: requests fail or find nothing. The exceptions are functions that the game waits on in a loop, which report that work is finished.

| Library | Returns |
|---|---|
| Graphics | The functions that set up the display, and `sceDmaSend`, do what [the screen](game-code.md#the-screen) needs. `func_00396158`, `sceGsSwapDBuff`, `sceGsSetDefLoadImage` and `sceGsSetDefStoreImage` are the decompilation's. `sceGsExecLoadImage` and `sceGsExecStoreImage` copy an image into video memory and out of it. The others return 0: transfers are finished. `sceGsSyncV` waits for the next vertical blank, calls the handler that `sceGsSyncVCallback` was given, and returns the field. |
| VU0 math | The calculated result. See [above](#vu0-math). |
| Pad | The real pad state. See below. |
| CD/DVD and files | `sceCdSync` returns 0 (idle) and `sceCdDiskReady` returns 2 (ready). Searches and reads return 0 (failed). `sceOpen` and `sceWrite` return -1 (failed). |
| Memory card | Real results, from cards that are folders on the player's system. See [below](#memory-cards). |
| IOP RPC (SIF) | Transfers, module loads and restarts succeed at once: `SifDmaStat` returns -1 (finished), and `func_003B2148`, `func_003B5E50`, `sceSifLoadModule`, `sceSifSyncIop` and `sceSifRebootIop` return 1. `sceSifAllocIopHeap` returns 0 (no memory). The rest return 0. |
| Kernel | Threads and semaphores work. See [below](#threads). `AddIntcHandler` returns -1: no handler is added. `EnableIntc` returns 0. `func_003B0640`, which writes the processor's cache back to memory, has nothing to do. |
| CRI ADX and Sofdec | The functions that read files return real results. See [below](#reading-files). So do the players for [music](#playing-music) and [movies](#playing-movies). The rest return 0. |
| Sound layer above `Sde*` | Real results for [music](game-code.md#music), from the decompilation's code. `func_00372C80` does nothing. `Obj0000_Set_Field_80_372C68` returns its argument, as the original does. |
| `Sde*` sound driver | Real results for [effects](sound.md#the-sound-driver), mostly from the decompilation's code. `StoreSoundEntry_3749D8` and `func_00374AE0` (reverb) and `SdeSsqHedOpen` (sequences) do nothing. |

## Threads

The PS2 runs one thread at a time: the ready one with the highest priority, until it waits or makes a more important one ready. The game counts on that, and doesn't protect what its threads share.

Each PS2 thread is a thread of the system in the port, but only the one whose turn it is runs. The rest wait in the kernel stand-ins, which choose the next one by the PS2's rules. So game code needs no locks here either.

- A thread that's ended while it waits leaves its code with `longjmp`, because a system's thread can't be stopped safely from outside.
- When every thread waits, nothing could wake one: the port has no interrupts. The stand-ins log an error, and the main thread's call returns -1.
- Only threads that `CreateThread` made, and the main one, may call these functions.

## Reading files

The game reads its files through CRI's ADXF functions. It loads `_DATA.AFS` as partition 0, reads `GodHand.fst` to find a file's number by its name, then opens the file by that number.

| Function | ADXF name | Does |
|---|---|---|
| `func_00322AF8` | `ADXF_LoadPartitionNw` | Loads an archive at the top of the disc as a partition |
| `func_00322A68` | `ADXF_LoadPartitionFromAfsNw` | Loads an archive inside another partition |
| `func_00323000` | `ADXF_GetPtStat` | Status of the partition loaded last |
| `func_00322F58` | `ADXF_StopPtLd` | Nothing, because no load is ever still running |
| `func_00323618` | `ADXF_Open` | Opens a file at the top of the disc. Case doesn't matter |
| `func_00323918` | `ADXF_OpenAfs` | Opens a file in a partition by its number |
| `func_00323E80` | `ADXF_ReadNw` | Reads 2048-byte sectors and moves the position |
| `func_00324258` | `ADXF_Seek` | Moves the position, and keeps it inside the file |
| `func_003243C8` | `ADXF_GetFsizeSct` | Size in sectors |
| `func_003244C8` | `ADXF_GetStat` | 1 stopped, 3 finished, 4 failed |
| `func_00324008` | `ADXF_StopNw` | Marks the file as stopped |
| `ADXF_Close` | | Frees the handle. There are 16, as on the PS2 |

The ADXF names come from the messages in the library and from what the functions do. Differences from the PS2:

- The PS2 reads in the background. The port finishes each read before the function returns, so the game never sees status 2 (reading), and a large read holds up the thread that asked for it.
- The library fills a table in memory that the game gives it when it loads a partition. The port keeps its own table and leaves that memory alone, since only the library reads it.
- `func_003244C8` returns 3 (finished) without a handle, where the original returns -3. The game waits for 3 without checking that the file opened, so it would never stop waiting.

A file that doesn't exist or can't be read is logged. After a failed read the status is 4, as on the PS2, and the game keeps waiting.

The `sceCd*` functions and `sceOpen` still do nothing. In the game's own code, the first load a PS2 module or check the disc drive, and the second opens the PS2's text console.

## Playing music

`bindings/music.cpp` has CRI's player for music (ADXT). The game reaches most of it through its sound layer, so only the last two functions here are in the list of what the game calls.

| Function | ADXT name | Does |
|---|---|---|
| `func_00329438`, `func_003297A8` | `ADXT_Create` | Makes a player for a number of channels, or for one. There are 16, as on the PS2 |
| `ADXT_Destroy` | | Stops a player and frees it |
| `func_0032BB48` | `ADXT_StartAfs` | Plays a file in a partition by its number |
| `ADXT_Stop` | | Stops it |
| `func_0032B300` | `ADXT_Pause` | Pauses it or lets it go on. A player can be paused before it starts |
| `func_0032B188` | `ADXT_SetLpFlg` | Whether to repeat a file that has a loop |
| `ADXT_SetOutVol` | | The volume, in tenths of a decibel below the file's own |
| `ADXT_SetReloadTime` | | Nothing: the port decides when to read |
| `GuardedCall_00329FD0_329F98` | `ADXT_GetStat` | 0 stopped, 1 starting, 3 playing, 5 finished, 6 failed |
| `func_0032BAF0` | `ADXT_SetKeyString` | Works out what [unscrambles the files](sound.md#adx) |
| `Forward33F690_325DD8` | `ADXMNG_CallMainServerFunctions` | Reads and decodes more of everything that plays |

A handle is a number from 1. The game's code keeps it in 4 bytes, so it can't be a pointer.

The PS2 reads and decodes in the background. The port does it in `Forward33F690_325DD8`, which the game calls once per frame, and stays up to 1.4 seconds ahead. [libps2host](../libps2host/README.md) plays the samples. A file has to be [ADX](sound.md#adx) with 48,000 samples a second. A file that can't be played is logged.

## Playing movies

`bindings/movies.cpp` has CRI's player for movies (mwPly). [Movies](movies.md) describes the files, and how picture and sound stay together.

| Function | Does |
|---|---|
| `func_003452D8`, `mwPlyFinishSfdFx` | Starts the library, with how many vertical blanks there are in a second, and ends it |
| `mwPlySetMallocFn` | Sets where to get memory. The port only keeps the pictures there that the game has |
| `mwPlyCalcWorkCprmSfd` | Returns 0: the port needs no other memory from the game |
| `mwPlySetTimerCh` | Nothing: the port doesn't use the PS2's timers |
| `func_00343E28`, `Forward3443E0_3443C8` | Makes a player, and removes it. The port has 8 |
| `mwPlyStartAfs`, `Forward345EE0_345EC8` | Plays a file in a partition by its number, and stops it |
| `func_00345F48`, `func_00345B88` | Pauses it or lets it go on, and says whether it's paused |
| `mwPlyGetStat` | 0 stopped, 1 starting, 2 playing, 3 finished, 4 failed |
| `mwPlySetOutVol` | The volume, in tenths of a decibel below the file's own |
| `Forward325F20_3466A8` | Goes on with everything that plays. The game calls it once a frame |
| `func_003447A8`, `mwPlyRelFrm` | Gets the picture that's due, and gives it back |

The other 10 still do nothing. They play a movie in a loop, change its brightness, or make other kinds of pictures.

## Pad

`scePadRead` is `func_00397D20` in the decompilation. It fills in the 32 bytes the PS2 library does:

| Byte | Contents |
|---|---|
| 0 | 0 |
| 1 | Mode and length: `0x41` digital, `0x73` analog, `0x79` analog with pressure |
| 2, 3 | Buttons. A clear bit is a held button |
| 4 to 7 | Right stick X and Y, then left stick X and Y. `0x80` is centred |
| 8 to 19 | Pressure: right, left, up, down, triangle, circle, cross, square, L1, R1, L2, R2 |
| 20 to 31 | 0 |

A pad starts in digital mode. The game switches it to analog mode, then turns pressure on, and it reads all 12 pressure values. Each request finishes at once.

Keyboards and most gamepads don't measure pressure, so a held button reads as `0xFF`. L2 and R2 follow a gamepad's analog triggers.

`scePadSetActAlign` says which byte of `scePadSetActDirect` is for which motor, and the gamepad vibrates with them if it can. The small motor is either on or off, and the big one has 255 speeds.

[BUILDING.md](BUILDING.md#controls) lists the controls.

## Memory cards

The two cards are [folders of plain files](../libps2host/README.md#memory-cards). The functions return what the PS2's library and card manager do, down to the error numbers and the limits: 8 MB, 31 characters in a name and three open files.

A request is done at once, but its result waits for `sceMcSync`, as on the PS2. These say whether it was taken:

| Returns | Means |
|---|---|
| 0 | It was, and `sceMcSync` gives its result |
| -100 | `sceMcInit` hasn't been called |
| -200 | The result of the one before it hasn't been fetched |
| -210 | Its name is missing or empty |

The first request to a card only returns -1, which tells a game that the card is new. Slots other than the first of each port are those of a Multitap, and have no card.

Nothing in the port calls these functions yet. The game's screens for saving and loading are MIPS code in one of its modules.
