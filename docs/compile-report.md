# Matched code that compiles

How much of the decompilation's matched C and C++ compiles, unchanged, with Apple clang for 64-bit ARM. `scripts/compile_report.py` produces the numbers. CI runs it on every pull request and every push to `main` that changes more than documentation, and shows the current numbers in the job summary.

<!-- begin result -->
Matched C and C++ that compiles for 64-bit ARM macOS:

| | Bytes | Functions | Files |
|---|---:|---:|---:|
| **Compiles** | 1,221,516 / 2,012,228 (60.70%) | 6,683 / 9,662 (69.17%) | 3,272 / 4,208 (77.76%) |

Of the code that compiles:

| | Bytes | Functions | Files |
|---|---:|---:|---:|
| Uses a struct with the wrong layout on 64-bit | 924,444 / 1,221,516 (75.68%) | 4,368 / 6,683 (65.36%) | 1,858 / 3,272 (56.78%) |
| - of which the decompilation's own checks catch | 729,496 / 1,221,516 (59.72%) | 3,324 / 6,683 (49.74%) | 1,227 / 3,272 (37.50%) |
| Casts between pointers and 32-bit integers | 546,940 / 1,221,516 (44.78%) | 2,132 / 6,683 (31.90%) | 706 / 3,272 (21.58%) |
| Calls a function that isn't declared | 262,048 / 1,221,516 (21.45%) | 1,930 / 6,683 (28.88%) | 449 / 3,272 (13.72%) |
| None of these problems found | 162,836 / 1,221,516 (13.33%) | 1,484 / 6,683 (22.21%) | 1,092 / 3,272 (33.37%) |

Decompilation commit `3d4c70b2143b`, Apple clang version 17.0.0 (clang-1700.0.13.3), target `arm64-apple-macos13.0`.
<!-- end result -->

## What the numbers mean

**Matched.** The decompilation commits its progress as `progress/report.json`. A function is matched if that file gives it a 100% match (`fuzzy_match_percent` is 100). The script counts matched functions in units whose source is a `.c` or `.cc` file, using the function sizes from the same file. It leaves out `src/cod/eesyscalls.s`, which is assembly (138 functions, 2,208 bytes), and stops with an error if its totals, with that file added back, don't equal the totals in the report.

**Compiles.** Each source file is compiled to an object file on its own, as C89 or C++98 with GNU extensions. If the file compiles, all its matched functions count. If it doesn't, none do, even if only one function is at fault, so the number is a lower bound. Assembling counts too: MIPS inline assembly that clang can parse but not assemble is a failure.

The decompilation isn't modified. Before compiling, the script makes copies in the build directory with these changes:

- The `section(".text.name")` attribute on every function is removed. It tells the original linker script where to put the function, and macOS rejects the name. With it left in, no file compiles.
- The struct size and offset checks are removed, so a failed check counts as a layout problem and not a compile failure.
- `GODHAND_PORT` is defined, which is the decompilation's own switch for leaving out `INCLUDE_ASM` functions. Those aren't matched, so they don't count.

Apple clang turns calls to undeclared functions into errors, even in C89, where they're allowed. The script allows them and counts them separately. An unknown `__builtin_` function still counts as a failure.

**Uses a struct with the wrong layout.** Pointers are 4 bytes on the PlayStation 2 and 8 here, so a struct that holds one changes size. A file counts if one of the decompilation's checks fails in it, or if a struct it uses has a different size or field offset than it has with 4-byte pointers. For the comparison, the script compiles every file again for a target with 4-byte pointers and an 8-byte `long`, like the original compiler. Every check in the decompilation passes on that target, which confirms it gives the original layouts. A file counts if it uses such a struct anywhere, so some of its functions may be unaffected.

**Casts between pointers and 32-bit integers.** The file compiles, but clang warns that a cast loses half of a pointer or builds a pointer from a 32-bit integer.

**Calls a function that isn't declared.** The compiler assumes the function returns `int`, which cuts a returned pointer in half, and that its arguments have their default types, which breaks `float` arguments.

"None of these problems found" doesn't mean the code is correct. The script can't see code that reads a field through a hard-coded offset, such as `*(int *)((char *)p + 0x40)`.

## Why files fail

<!-- begin causes -->
936 files don't compile. They hold 2,979 matched functions (790,712 bytes). A file can have more than one cause, so the rows add up to more than the total. "Only cause" counts the files where nothing else was found.

| Cause | Files | Functions | Bytes | Only cause: files | Only cause: bytes |
|---|---:|---:|---:|---:|---:|
| **Old GCC 2.95/SN dialect (C and C++)** | 43 | 648 | 34,492 | 34 | 14,080 |
| Compiler built-ins that no longer exist | 28 | 158 | 11,800 | 24 | 7,752 |
| Conflicting declarations of the same name | 8 | 424 | 17,884 | 4 | 4,384 |
| Arrays of a struct that isn't defined yet | 3 | 10 | 1,340 | 3 | 1,340 |
| Type names redefined through macros | 3 | 352 | 7,140 | 2 | 320 |
| Return and function pointer mismatches that were only warnings | 2 | 54 | 3,148 | 1 | 284 |
| **MIPS-only code** | 680 | 1,475 | 574,916 | 618 | 475,836 |
| Inline assembly: VU0 macro mode | 627 | 1,385 | 553,176 | 560 | 447,836 |
| Inline assembly: FPU instructions and `f` constraints | 32 | 32 | 15,172 | 26 | 8,124 |
| Inline assembly: MMI (128-bit integer) | 0 | 0 | 0 | 0 | 0 |
| Inline assembly: EE kernel system calls | 3 | 16 | 684 | 3 | 684 |
| Inline assembly: other MIPS instructions and registers | 24 | 48 | 12,932 | 23 | 12,144 |
| 128-bit vector types | 0 | 0 | 0 | 0 | 0 |
| **32-bit assumptions** | 284 | 1,666 | 300,796 | 215 | 181,624 |
| Struct padding that goes negative when pointers grow | 143 | 856 | 124,280 | 103 | 73,904 |
| Pointers and integers converted into each other | 130 | 822 | 180,376 | 90 | 103,224 |
| `size_t` assumed to be `unsigned int` | 17 | 17 | 884 | 17 | 884 |
| **PS2 SDK and middleware headers** | 0 | 0 | 0 | 0 | 0 |
| **Anything else** | 0 | 0 | 0 | 0 | 0 |
<!-- end causes -->

[compile-failures.csv](compile-failures.csv) lists every file that fails, with its causes. Two compiles find them: the 64-bit one, and the one with 4-byte pointers, which shows errors that come after a 64-bit error stops the first. An error can still hide another, so a file may have causes that aren't listed.

- **MIPS-only code** is the largest cause. Nearly all of it is VU0 vector code, written as macros around inline assembly in a few shared headers (`vu0.h`, `cVec.h`, `capVu0.h` and similar). The rest is square roots and conversions on the FPU, `sync` and status register instructions, `mult` results and system calls.
- **128-bit types and MMI** cause no failure of their own. Clang supports the 16-byte integer type the code uses, but Microsoft's compiler doesn't. The files that include the MMI header, `godhand/mmi.h`, hold no matched functions.
- **32-bit assumptions** are structs padded with `char pad[0x50 - sizeof(Base)]`, where `Base` outgrows the space, and pointers stored in or passed as `int`.
- **Old compiler dialect** is mostly `__builtin_next_arg`, `__builtin_delete` and similar built-ins that GCC has since dropped.
- **PS2 SDK and middleware headers** cause no failures, because the decompilation doesn't include any. It declares what it needs itself.

On Windows, `long` is 4 bytes. On the PlayStation 2, macOS and Linux (64-bit) it's 8. Code that uses `long` as a 64-bit type compiles here but needs a fixed-size type there.

### Examples

<!-- begin examples -->
Inline assembly: VU0 macro mode:

- `src/cod/00100378.c:43: expected comma`
- `src/cod/00100ce0.c:63: invalid input constraint 'f' in asm`
- `src/cod/002a7338.c:19: unrecognized instruction mnemonic`

Inline assembly: FPU instructions and `f` constraints:

- `src/cod/001067b8.c:66: invalid output constraint '=f' in asm`

Inline assembly: EE kernel system calls:

- `src/cod/00396560.c:7: unknown register name '$2' in asm`

Inline assembly: other MIPS instructions and registers:

- `src/cod/0030b148.c:43: expected comma`
- `src/cod/0031de10.c:27: invalid output constraint '=l' in asm`
- `src/cod/00397780.c:18: unknown register name '$28' in asm`

Struct padding that goes negative when pointers grow:

- `include/godhand/cIDBaseScreen.h:38: array is too large (18446744073709551608 elements)`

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
