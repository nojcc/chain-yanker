# Matched code that compiles

How much of the decompilation's matched C and C++ compiles with Apple clang for 64-bit ARM, using the port's replacements for some of its headers. `scripts/compile_report.py` produces the numbers. CI runs it on every pull request and every push to `main` that changes more than documentation, and shows the current numbers in the job summary.

<!-- begin result -->
Matched C and C++ that compiles for 64-bit ARM macOS:

| | Bytes | Functions | Files |
|---|---:|---:|---:|
| **Compiles** | 1,749,840 / 1,967,136 (88.95%) | 8,074 / 9,498 (85.01%) | 3,881 / 4,098 (94.70%) |
| With the decompilation's own `godhand/PadRec.h`, `godhand/cDvd.h`, `godhand/cIDBase.h`, `godhand/cIDManager.h`, `godhand/cMovie.h`, `godhand/cSnd.h`, `godhand/cTaskManager.h`, `godhand/cTaskWork.h`, `godhand/fpu.h`, `godhand/gameWork.h`, `godhand/menuCtl.h`, `godhand/seqNode.h`, `godhand/sndStream.h`, `godhand/tim2.h`, `godhand/vu0.h` | 1,260,052 / 1,967,136 (64.06%) | 6,817 / 9,498 (71.77%) | 3,269 / 4,098 (79.77%) |

Left out of the port, and of these numbers: 164 matched functions (45,092 bytes) of the sound test menu.

Of the code that compiles:

| | Bytes | Functions | Files |
|---|---:|---:|---:|
| Uses a struct with the wrong layout on 64-bit | 1,430,424 / 1,749,840 (81.75%) | 5,637 / 8,074 (69.82%) | 2,371 / 3,881 (61.09%) |
| - of which the decompilation's own checks catch | 1,227,580 / 1,749,840 (70.15%) | 4,517 / 8,074 (55.95%) | 1,704 / 3,881 (43.91%) |
| Casts between pointers and 32-bit integers | 839,448 / 1,749,840 (47.97%) | 2,868 / 8,074 (35.52%) | 930 / 3,881 (23.96%) |
| Calls a function that isn't declared | 357,660 / 1,749,840 (20.44%) | 2,277 / 8,074 (28.20%) | 529 / 3,881 (13.63%) |
| None of these problems found | 177,536 / 1,749,840 (10.15%) | 1,575 / 8,074 (19.51%) | 1,177 / 3,881 (30.33%) |

Decompilation commit `3d4c70b2143b`, Apple clang version 17.0.0 (clang-1700.0.13.3), target `arm64-apple-macos13.0`.
<!-- end result -->

## What the numbers mean

**Matched.** The decompilation commits its progress as `progress/report.json`. A function is matched if that file gives it a 100% match (`fuzzy_match_percent` is 100). The script counts matched functions in units whose source is a `.c` or `.cc` file, using the function sizes from the same file. It leaves out `src/cod/eesyscalls.s`, which is assembly (138 functions, 2,208 bytes), and the functions the port leaves out, which `chain-yanker/excluded.json` lists. It stops with an error if its totals, with both added back, don't equal the totals in the report.

**Compiles.** Each source file is compiled to an object file on its own, as C89 or C++98 with GNU extensions. If the file compiles, all its matched functions count. If it doesn't, none do, even if only one function is at fault, so the number is a lower bound. Assembling counts too: MIPS inline assembly that clang can parse but not assemble is a failure.

The port's versions of some headers come first on the include path. The row below the main number names them, and shows how much compiles with the decompilation's own versions, on the same set of functions.

The decompilation isn't modified. Before compiling, the script makes copies in the build directory with these changes:

- The `section(".text.name")` attribute on every function is removed. It tells the original linker script where to put the function, and macOS rejects the name. With it left in, no file compiles.
- The struct size and offset checks are removed, so a failed check counts as a layout problem and not a compile failure.
- Padding that fills the space after a struct, such as `char pad[0x50 - sizeof(Base)]`, is cut to 1 byte where the struct has outgrown it. C has no way to write less. The port's build does the same to every file it takes from the decompilation. These files count as using a struct with the wrong layout.
- `GODHAND_PORT` is defined, which is the decompilation's own switch for leaving out `INCLUDE_ASM` functions. Those aren't matched, so they don't count.

Apple clang turns calls to undeclared functions into errors, even in C89, where they're allowed. The script allows them and counts them separately. An unknown `__builtin_` function, or a VU0 or FPU macro that the port doesn't have, still counts as a failure.

**Uses a struct with the wrong layout.** Pointers are 4 bytes on the PlayStation 2 and 8 here, so a struct that holds one changes size. A file counts if one of the decompilation's checks fails in it, or if a struct it uses has a different size or field offset than it has with 4-byte pointers. For the comparison, the script compiles every file again for a target with 4-byte pointers and an 8-byte `long`, like the original compiler. Every check in the decompilation passes on that target, which confirms it gives the original layouts. A file counts if it uses such a struct anywhere, so some of its functions may be unaffected.

**Casts between pointers and 32-bit integers.** The file compiles, but clang warns that a cast loses half of a pointer or builds a pointer from a 32-bit integer.

**Calls a function that isn't declared.** The compiler assumes the function returns `int`, which cuts a returned pointer in half, and that its arguments have their default types, which breaks `float` arguments.

"None of these problems found" doesn't mean the code is correct. The script can't see code that reads a field through a hard-coded offset, such as `*(int *)((char *)p + 0x40)`.

## Why files fail

<!-- begin causes -->
217 files don't compile. They hold 1,424 matched functions (217,296 bytes). A file can have more than one cause, so the rows add up to more than the total. "Only cause" counts the files where nothing else was found.

| Cause | Files | Functions | Bytes | Only cause: files | Only cause: bytes |
|---|---:|---:|---:|---:|---:|
| **Old GCC 2.95/SN dialect (C and C++)** | 44 | 653 | 35,672 | 36 | 23,148 |
| Compiler built-ins that no longer exist | 28 | 158 | 11,800 | 25 | 10,000 |
| Conflicting declarations of the same name | 9 | 429 | 19,064 | 4 | 4,384 |
| Arrays of a struct that isn't defined yet | 3 | 10 | 1,340 | 3 | 1,340 |
| Type names redefined through macros | 3 | 352 | 7,140 | 2 | 320 |
| Return and function pointer mismatches that were only warnings | 2 | 54 | 3,148 | 1 | 284 |
| **MIPS-only code** | 27 | 63 | 13,452 | 26 | 12,664 |
| Inline assembly: VU0 macro mode | 0 | 0 | 0 | 0 | 0 |
| Inline assembly: FPU instructions and `f` constraints | 0 | 0 | 0 | 0 | 0 |
| Inline assembly: MMI (128-bit integer) | 0 | 0 | 0 | 0 | 0 |
| Inline assembly: EE kernel system calls | 3 | 16 | 684 | 3 | 684 |
| Inline assembly: other MIPS instructions and registers | 24 | 47 | 12,768 | 23 | 11,980 |
| 128-bit vector types | 0 | 0 | 0 | 0 | 0 |
| **32-bit assumptions** | 155 | 860 | 181,484 | 146 | 168,172 |
| Struct padding that goes negative when pointers grow | 0 | 0 | 0 | 0 | 0 |
| Pointers and integers converted into each other | 138 | 843 | 180,600 | 129 | 167,288 |
| `size_t` assumed to be `unsigned int` | 17 | 17 | 884 | 17 | 884 |
| **PS2 SDK and middleware headers** | 0 | 0 | 0 | 0 | 0 |
| **Anything else** | 0 | 0 | 0 | 0 | 0 |
<!-- end causes -->

[compile-failures.csv](compile-failures.csv) lists every file that fails, with its causes. Two compiles find them: the 64-bit one, and the one with 4-byte pointers, which shows errors that come after a 64-bit error stops the first. An error can still hide another, so a file may have causes that aren't listed.

- **32-bit assumptions** are the largest cause: mostly pointers stored in or passed as `int`.
- **Old compiler dialect** is mostly `__builtin_next_arg`, `__builtin_delete` and similar built-ins that GCC has since dropped.
- **MIPS-only code** that's left is `sync`, cache, interrupt and status register instructions, `$gp` accesses, 64-bit products from `multu` and system calls. Nothing fails because of VU0 or FPU instructions any more: the port has [its own versions](vu0.md) of `vu0.h` and `fpu.h`.
- **128-bit types and MMI** cause no failure of their own. Clang supports the 16-byte integer type the code uses, but Microsoft's compiler doesn't. The files that include the MMI header, `godhand/mmi.h`, hold no matched functions.
- **PS2 SDK and middleware headers** cause no failures, because the decompilation doesn't include any. It declares what it needs itself.

On Windows, `long` is 4 bytes. On the PlayStation 2, macOS and Linux (64-bit) it's 8. Code that uses `long` as a 64-bit type compiles here but needs a fixed-size type there.

### Examples

<!-- begin examples -->
Inline assembly: EE kernel system calls:

- `src/cod/00396560.c:7: unknown register name '$2' in asm`

Inline assembly: other MIPS instructions and registers:

- `src/cod/0030b148.c:43: expected comma`
- `src/cod/0031de10.c:27: invalid output constraint '=l' in asm`
- `src/cod/00397780.c:18: unknown register name '$28' in asm`

Pointers and integers converted into each other:

- `src/cod/00100280.c:64: incompatible integer to pointer conversion initializing 'void *' with an expression of type 'int' [-Wint-conversion]`
- `src/cod/00102ee0.c:36: incompatible pointer to integer conversion passing 'void *' to parameter of type 'int' [-Wint-conversion]`
- `src/cod/001030c8.c:49: incompatible integer to pointer conversion assigning to 'unsigned char *' from 'int' [-Wint-conversion]`

`size_t` assumed to be `unsigned int`:

- `src/cod/0031fb98.cc:31: 'operator new' takes type size_t ('unsigned long') as first parameter`

Compiler built-ins that no longer exist:

- `src/cod/001004c8.c:540: use of unknown builtin '__builtin_delete' [-Wimplicit-function-declaration]`
- `src/cod/0038adc8.cc:1218: use of undeclared identifier '__builtin_next_arg'; did you mean '__builtin_carg'?`

Conflicting declarations of the same name:

- `src/cod/000000.c:2007: conflicting types for 'func_003A52F0'`
- `src/cod/00241eb0.c:34: redefinition of 'self' with a different type: 'char *' vs 'cEm00 *' (aka 'struct cEm00 *')`
- `src/cod/003984d8.c:110: redeclaration of 'D_003F8674' with a different type: 'volatile int' vs 'int'`

Arrays of a struct that isn't defined yet:

- `src/cod/00326b98.c:3: array has incomplete element type 'struct SJXE'`

Type names redefined through macros:

- `src/cod/000000.c:599: cannot combine with previous 'char' declaration specifier`

Return and function pointer mismatches that were only warnings:

- `src/cod/00320388.c:517: non-void function 'sfmpv_ErrFn' should return a value [-Wreturn-mismatch]`
- `src/cod/0033c7f8.c:40: incompatible function pointer types assigning to 'void (*)(void)' from 'void (int *, int, int)' [-Wincompatible-function-pointer-types]`
<!-- end examples -->
