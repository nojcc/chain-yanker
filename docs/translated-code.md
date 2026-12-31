# Translated code

A pointer takes 4 bytes on the PlayStation 2 and 8 on the systems that the port is for. Code for the PS2 counts on the 4 in many places: structures that hold pointers, data from the disc that has them, and addresses that are kept in an `int`. `scripts/translate.py` rewrites C so that all of that stays true. A pointer becomes an unsigned 32-bit number, the address that it would have on the PS2:

```c
int First(Node* n) {      int First(u32 n) {
    return n->value;          return PTR(Node *, n)->value;
}                         }
```

`PTR` adds the start of a block of memory that is laid out like the PS2's, which is [part of `libps2host`](../libps2host/README.md#memory).

## How it works

- **clang does the reading.** The script gets the syntax tree from `clang`, for a processor with 4-byte pointers, and changes only the parts of the text that involve pointers. Every line keeps its number, so error messages and debuggers show the original file.
- **Variables are in the block.** Those that the PS2 has at a known address are there. The file's own ones get a place after the PS2's memory. A local variable is an ordinary one unless something takes its address. Then it's on a stack in the block.
- **Functions have numbers.** A pointer to a function is its address on the PS2, or a number made from its name. A call through a pointer looks up which function that is.
- **Other code needs a bridge.** Translated code can't call a function that takes the host's pointers, such as C's `memcpy`. The script reads the header that declares it and writes a function that converts them. That one also [changes how floats are rounded](#floats).
- **C++ code sees the same data.** For the port's C++ code and tests, the script writes copies of the shared headers with `Ps2Host::Pointer` in place of pointers. An array whose length is a calculation that C++ doesn't allow gets the length as a number. What a header has only for C++ is left out. The type `u_long`, which macOS and Linux also have, is called `ps2_u_long` there.
- **Small parameters are cut off.** The PS2's compiler passes a `char` or a `short` as a whole register, and a caller that doesn't know the type can leave more in it. A translated function drops what doesn't fit, as the original does.

The comments at the top of the script say how to run it. [`cmake/Translate.cmake`](../cmake/Translate.cmake) does that as a part of the build, which needs clang even if another compiler builds the program.

## Floats

The PS2 has instructions for `float` math that cut off what doesn't fit in the result, where today's processors round to the nearest number. A game can depend on that. For example, the level of a track of music goes up by 0.1 in a frame, and ends after 11 frames instead of 10.

A translated function that has a `float` in it starts with `ENTER_FLOATS`, which sets the processor to round like the PS2 until the function returns ([`ps2host/rounding.h`](../libps2host/README.md#rounding)). These round to the nearest number, as they do in the original:

- **Constants.** `1.0f / 3.0f` is worked out by the compiler, as by the original one. `CONSTANT` makes sure of that.
- **Doubles.** The PS2 has no instructions for them, only functions. The translated code calls functions too, such as `Ps2_MultiplyDoubles`, also to make a `float` of a `double`.
- **Other code,** such as C's library, drawing and sound. The functions of the bridge set the processor back while they run. The ones for VU0 and the FPU don't, because [they work like the PS2's](vu0.md#float-arithmetic).

Compilers don't expect the rounding to change, so all of this is built with `-frounding-math`.

A result can still differ from the PS2's in the last bit, because [the PS2 isn't always exact](vu0.md#where-results-can-differ-from-the-hardware). And ordinary `float` math has infinities, which the PS2 doesn't.

## What it refuses

The script stops with an error at anything it doesn't know, instead of guessing. That includes:

- `long`, and numbers such as `1L`. They have 8 bytes on the PS2, but not on every system. `long long` always does.
- A value for a variable that has an address on the PS2. That memory belongs to the game's data.
- An array whose length isn't constant, if something takes its address.
- `++` and `--` with a `double`, and a `long long` that becomes a `float` or a `double`. The PS2 has functions for these too, but nothing has needed them.
- C++.

`tests/translate` has a made-up program that uses pointers in every way the script knows. `tests/translate_test.cpp` runs it, and `tests/test_translate.py` checks the messages.
