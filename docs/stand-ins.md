# PS2 stand-ins

The game calls 217 functions from the PS2's own libraries, listed in [platform-calls.md](platform-calls.md). `chain-yanker/platform/libps2` has a stand-in for each, in one C file and one header per library. The pad functions return real input. The others do nothing yet: they log their name the first time they're called and return a fixed value.

No game code is built into the program yet, so nothing calls them outside the tests. The sound test menu's functions have no stand-ins, because the port leaves the menu out.

## Signatures

<!-- begin summary -->
| Library | Stand-ins | Confirmed | Unconfirmed: from source files | Unconfirmed: declared nowhere |
|---|---:|---:|---:|---:|
| vu0 | 26 | 15 | 11 | 0 |
| cri | 56 | 5 | 51 | 0 |
| sound-layer | 24 | 1 | 23 | 0 |
| sde | 22 | 11 | 11 | 0 |
| graphics | 18 | 3 | 13 | 2 |
| pad | 11 | 11 | 0 | 0 |
| files | 11 | 0 | 9 | 2 |
| sif | 13 | 1 | 11 | 1 |
| kernel | 19 | 4 | 15 | 0 |
| memcard | 17 | 0 | 0 | 17 |
| **Total** | **217** | **51** | **144** | **22** |
<!-- end summary -->

- **Confirmed**: a header in the decompilation declares the function, and the stand-in's signature is the same.
- **Unconfirmed**: no header does. The stand-in is marked `PS2_UNCONFIRMED`, and its parameters or return type may be wrong.
  - **From source files**: the decompilation's `.c` or `.cc` files define or declare the function. Where they disagree, the definition wins, but a parameter or result is a pointer if any of them says so. A pointer and an `int` are both 4 bytes on the PS2, so the original code can mix them. Parameters that every file calls `int` may still hold pointers.
  - **Declared nowhere**: the signature comes from the public documentation of the open-source PS2SDK for the memory card, or from the registers the function reads.

[stand-ins.csv](stand-ins.csv) has every signature.

`scripts/stand_ins.py` checks that every function the port needs has exactly one stand-in, that confirmed signatures match the decompilation's headers, and that unconfirmed ones are marked and agree with its source files. It fails if a signature stops matching. If the decompilation only renames a function or adds a header for it, the script prints a note.

Some functions have a different name in the decompilation's code than in the list. Their headers define the listed name as a macro, so `sceOpen` compiles to `func_003B4220`, the name game code calls.

## What they return

The values describe a console with nothing attached or loaded: requests fail or find nothing. The exceptions are functions that the game waits on in a loop, which report that work is finished.

| Library | Returns |
|---|---|
| Graphics | 0: transfers are finished and nothing is drawn. |
| VU0 math | Nothing is calculated. Output vectors and matrices keep their old contents, and `sceVu0InnerProduct` returns 0. |
| Pad | The real pad state. See below. |
| CD/DVD and files | `sceCdSync` returns 0 (idle) and `sceCdDiskReady` returns 2 (ready). Searches and reads return 0 (failed). `sceOpen` and `sceWrite` return -1 (failed). |
| Memory card | `sceMcInit` and `sceMcEnd` return 0 (success). The others return -1: the request is refused, and `sceMcSync` has nothing to wait for. |
| IOP RPC (SIF) | Transfers, module loads and restarts succeed at once: `SifDmaStat` returns -1 (finished), and `func_003B2148`, `func_003B5E50`, `sceSifLoadModule`, `sceSifSyncIop` and `sceSifRebootIop` return 1. `sceSifAllocIopHeap` returns 0 (no memory). The rest return 0. |
| Kernel | -1: no thread, semaphore or handler is created. `EnableIntc` returns 0. |
| CRI ADX and Sofdec | 0: no handle and nothing playing. `func_00323000` and `func_003244C8` return 3, which ends the game's loading loops although nothing was loaded. `func_00322AF8` returns -1, because the game takes 0 as success. |
| Sound layer above `Sde*` | 0: nothing is playing. `Obj0000_Set_Field_80_372C68` returns its argument, as the original does. |
| `Sde*` sound driver | Functions that add, change or look up a sound entry return -1 (failed). The rest return 0. |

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

Keyboards and most gamepads don't measure pressure, so a held button reads as `0xFF`. L2 and R2 follow a gamepad's analog triggers. Vibration does nothing yet.

[BUILDING.md](BUILDING.md#controls) lists the controls.
