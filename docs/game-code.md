# Game code

The port builds the game's own code from the decompilation where it can. So far that's the code that finds a file by its name and loads it: the file table, the read queue `cDvd`, and the heaps `cHeap` that its buffers come from.

`game/files.h` in `chain-yanker` is how the rest of the port uses it. The program sets it up when it starts, and steps the queue once per frame.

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

| | Functions |
|---|---:|
| The decompilation's code, unchanged | 15 |
| The decompilation's code, with edits for 8-byte pointers | 9 |
| Written for the port: no matching C code | 2 |
| Written for the port: the matching code depends on the PS2's memory layout | 9 |
| Written for the port: C library | 4 |

**No matching C code:** `func_001FF858` (load the file table) and `func_00201290` (start the next job). They follow the original's behaviour.

**Depends on the PS2's memory layout:**

| Function | Why |
|---|---|
| `InitSlotTable_1FF800`, `LoadAndWaitReady_1FFBF0`, `AllocSlotEntry_1FFC60` | Hold a file handle or a path in an `int` |
| `FindEntryValue_1FF9C0` | Holds pointers in `int`s, and calls the lookup without the path, which happens to still be in the right register |
| `FreeObjectSlot_2018F0`, `func_002018D0`, `func_00201250` | Read the queue's fields by their offsets on the PS2 |
| `func_002A9648` | Reads a memory block's header by its offsets on the PS2 |
| `func_0030ECF8` | Puts the heaps at fixed PS2 addresses |

The second and third functions are part of the port's `func_001FF858`.

**C library:** `func_003A52F0`, `func_003A57C4`, `func_003A5678` and `func_003A9470` are `memset`, `strcpy`, `strcmp` and `strtok`.

## What 8-byte pointers break

- **Compiler errors find most problems, but not all.** Five of these functions compile without one and are still wrong: `func_002018D0`, `func_00201250` and `func_002A9648` read a struct by a number instead of a field's name, `func_002011B0` reads half of a pointer, and `cDvd_FileExist` declares a function that returns a pointer as `int`. Such code has to be found by reading it.
- **Structs that hold only the game's own data can grow.** `cDvd`, its jobs and the heap's block header have 8-byte pointers, and the decompilation's code works on them unchanged as long as it uses the fields' names and `sizeof`.
- **Structs that are loaded from the disc can't.** An entry in `GODHAND.FST` is 12 bytes, and the game writes addresses over its offsets. The port converts each entry to a 24-byte one when it loads the file, and checks every offset.
- **The heaps need more room,** because the structs in them grow. The port makes each twice as large as on the PS2.

`tests/game_files_test.cpp` checks all of this on a small made-up game.
