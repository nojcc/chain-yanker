# Matched code that compiles

How much of the decompilation's matched C and C++ compiles with Apple clang the way the port builds it: with 4-byte pointers, as on the PS2, and with the port's replacements for some of its headers. `scripts/compile_report.py` produces the numbers. CI runs it on every pull request and every push to `main` that changes more than documentation, and shows the current numbers in the job summary.

<!-- begin result -->
Matched C and C++ that compiles with 4-byte pointers:

| | Bytes | Functions | Files |
|---|---:|---:|---:|
| **Compiles** | 1,936,720 / 2,002,312 (96.72%) | 8,800 / 9,548 (92.17%) | 3,957 / 4,138 (95.63%) |
| - of which C++, which the port can't build yet | 64,624 / 2,002,312 (3.23%) | 51 / 9,548 (0.53%) | 47 / 4,138 (1.14%) |
| - of which calls a function that isn't declared | 454,560 / 2,002,312 (22.70%) | 2,858 / 9,548 (29.93%) | 625 / 4,138 (15.10%) |
| With the decompilation's own `godhand/fpu.h`, `godhand/sync.h`, `godhand/vu0.h` | 1,355,216 / 2,002,312 (67.68%) | 7,346 / 9,548 (76.94%) | 3,272 / 4,138 (79.07%) |

Left out of the port, and of these numbers: 164 matched functions (45,092 bytes) of the sound test menu.

Decompilation commit `193716ae1b80`, Apple clang version 17.0.0 (clang-1700.0.13.3), target `arm64_32-apple-watchos9.0`.
<!-- end result -->

## What the numbers mean

**Matched.** The decompilation commits its progress as `progress/report.json`. A function is matched if that file gives it a 100% match (`fuzzy_match_percent` is 100). The script counts matched functions in units whose source is a `.c` or `.cc` file, using the function sizes from the same file. It leaves out `src/cod/eesyscalls.s`, which is assembly (138 functions, 2,208 bytes), and the functions the port leaves out, which `chain-yanker/excluded.json` lists. It stops with an error if its totals, with both added back, don't equal the totals in the report.

**Compiles.** Each source file is compiled to an object file on its own, as C89 or C++98 with GNU extensions. If the file compiles, all its matched functions count. If it doesn't, none do, even if only one function is at fault, so the number is a lower bound. Assembling counts too: MIPS inline assembly that clang can parse but not assemble is a failure.

The target is `arm64_32`, a kind of 64-bit ARM whose pointers have 4 bytes. It's the one for which [the translator](translated-code.md) reads the game's code, before it writes code for the player's system. The number doesn't include what the translator itself refuses, or a function that can't be linked.

The port's versions of some headers come first on the include path. The last row names them, and shows how much compiles with the decompilation's own versions, on the same set of functions.

The decompilation isn't modified. Before compiling, the script makes copies in the build directory with these changes, which the port's build also makes to the files it takes from the decompilation:

- The `section(".text.name")` attribute on every function is removed. It tells the original linker script where to put the function, and macOS rejects the name. With it left in, no file compiles.
- `long` is replaced with `long long`, because it has 8 bytes on the PS2. The same goes for numbers such as `1UL`.

`GODHAND_PORT` is defined, which is the decompilation's own switch for leaving out `INCLUDE_ASM` functions. Those aren't matched, so they don't count.

The decompilation's own checks of struct sizes and offsets stay in. If one failed, its file would count as a failure under "Structs with another layout than the original's". None does, so the structs have the layout that they have on the PS2.

Apple clang turns calls to undeclared functions and conversions between pointers and integers into errors, even in C89, where the original compiler let them pass. The script allows them, as the port's build does. An unknown `__builtin_` function, or a VU0 or FPU macro that the port doesn't have, still counts as a failure.

**C++, which the port can't build yet.** The translator reads C only.

**Calls a function that isn't declared.** The compiler assumes the function returns `int` and that its arguments have their default types. With 4-byte pointers that's harmless for a pointer, but it still breaks a `float` argument or result, unless the port declares the function.

A file that compiles isn't necessarily correct. The script can't see code that relies on something else about the PS2, such as an argument that a caller leaves out because it's still in a register.

## Why files fail

<!-- begin causes -->
181 files don't compile. They hold 748 matched functions (65,592 bytes). A file can have more than one cause, so the rows add up to more than the total. "Only cause" counts the files where nothing else was found.

| Cause | Files | Functions | Bytes | Only cause: files | Only cause: bytes |
|---|---:|---:|---:|---:|---:|
| **Old GCC 2.95/SN dialect (C and C++)** | 42 | 595 | 40,044 | 40 | 39,804 |
| Compiler built-ins that no longer exist | 28 | 158 | 11,800 | 26 | 11,560 |
| Conflicting declarations of the same name | 8 | 424 | 17,884 | 7 | 11,064 |
| Arrays of a struct that isn't defined yet | 3 | 10 | 1,340 | 3 | 1,340 |
| Type names redefined through macros | 4 | 353 | 15,840 | 3 | 9,020 |
| **MIPS-only code** | 10 | 24 | 7,248 | 10 | 7,248 |
| Inline assembly: VU0 macro mode | 0 | 0 | 0 | 0 | 0 |
| Inline assembly: FPU instructions and `f` constraints | 0 | 0 | 0 | 0 | 0 |
| Inline assembly: MMI (128-bit integer) | 0 | 0 | 0 | 0 | 0 |
| Inline assembly: EE kernel system calls | 3 | 16 | 684 | 3 | 684 |
| Inline assembly: other MIPS instructions and registers | 7 | 8 | 6,564 | 7 | 6,564 |
| 128-bit vector types | 0 | 0 | 0 | 0 | 0 |
| **Assumptions about the size of types** | 131 | 131 | 18,540 | 129 | 18,300 |
| Structs with another layout than the original's | 0 | 0 | 0 | 0 | 0 |
| Functions for both `long` and `long long`, which are the same type in the port | 114 | 114 | 17,656 | 112 | 17,416 |
| `size_t` assumed to be `unsigned int` | 17 | 17 | 884 | 17 | 884 |
| **PS2 SDK and middleware headers** | 0 | 0 | 0 | 0 | 0 |
| **Anything else** | 0 | 0 | 0 | 0 | 0 |
<!-- end causes -->

[compile-failures.csv](compile-failures.csv) lists every file that fails, with its causes. An error can hide another, so a file may have causes that aren't listed.

- **Assumptions about the size of types** are the most common cause, all in C++. Classes with a function for both `long` and `long long` have two for the same type once `long` is replaced. The others declare `operator new` with an `unsigned int`, which isn't the target's `size_t`.
- **Old compiler dialect** is the largest cause by size. It's mostly `__builtin_next_arg`, `__builtin_delete` and similar built-ins that GCC has since dropped, and functions that one file declares in two ways.
- **MIPS-only code** that's left is cache, interrupt and status register instructions, `$gp` accesses, 64-bit products from `multu` and system calls. Nothing fails because of VU0 or FPU instructions, or `sync`: the port has [its own versions](vu0.md) of `vu0.h`, `fpu.h` and `sync.h`.
- **128-bit types and MMI** cause no failure of their own. Clang supports the 16-byte integer type the code uses, but Microsoft's compiler doesn't. The files that include the MMI header, `godhand/mmi.h`, hold no matched functions.
- **PS2 SDK and middleware headers** cause no failures, because the decompilation doesn't include any. It declares what it needs itself.

### Examples

<!-- begin examples -->
Inline assembly: EE kernel system calls:

- `src/cod/00396560.c:7: unknown register name '$2' in asm`

Inline assembly: other MIPS instructions and registers:

- `src/cod/0031de10.c:27: invalid output constraint '=l' in asm`
- `src/cod/00397780.c:18: unknown register name '$28' in asm`

Functions for both `long` and `long long`, which are the same type in the port:

- `src/cod/003874c0.cc:1023: class member cannot be redeclared`

`size_t` assumed to be `unsigned int`:

- `src/cod/0031fb98.cc:31: 'operator new' takes type size_t ('unsigned long') as first parameter`

Compiler built-ins that no longer exist:

- `src/cod/001004c8.c:540: use of unknown builtin '__builtin_delete' [-Wimplicit-function-declaration]`
- `src/cod/0038adc8.cc:1218: use of undeclared identifier '__builtin_next_arg'; did you mean '__builtin_carg'?`

Conflicting declarations of the same name:

- `src/cod/000000.c:2005: conflicting types for 'func_003A52F0'`
- `src/cod/00241eb0.c:34: redefinition of 'self' with a different type: 'char *' vs 'cEm00 *' (aka 'struct cEm00 *')`
- `src/cod/003984d8.c:110: redeclaration of 'D_003F8674' with a different type: 'volatile int' vs 'int'`

Arrays of a struct that isn't defined yet:

- `src/cod/00326b98.c:3: array has incomplete element type 'struct SJXE'`

Type names redefined through macros:

- `src/cod/000000.c:603: cannot combine with previous 'char' declaration specifier`
<!-- end examples -->
