# VU0 and FPU instructions

Hundreds of game functions use the PlayStation 2's vector unit 0 (VU0) directly. The decompilation writes them with macros that hold MIPS inline assembly, in `godhand/vu0.h` and `godhand/fpu.h`. The port has its own versions of those two headers, in portable C. It also has one of `godhand/sync.h`, whose instructions control the PS2's processor: its caches, its interrupts and the order of its memory accesses. The port has no use for any of those, so the macros in it do nothing.

| Path | Contents |
|---|---|
| `chain-yanker/ps2/include/replacements/godhand/` | `vu0.h`, `fpu.h` and `sync.h`, with the same macros as the decompilation's |
| `chain-yanker/ps2/vu0.c` | The VU0 registers and instructions |
| `chain-yanker/ps2/float.c` | PS2 float arithmetic, in integer code |
| `tests/vu0_test.c` | Tests with expected values worked out by hand |

`float.c` also has the FPU's `c.lt.s`. `vu0.c` also has `vitof0`.

The program also builds the decompilation's own vector math functions with these headers. See [stand-ins.md](stand-ins.md#vu0-math).

## How the replacement works

Game code includes `"godhand/vu0.h"`. With `ps2/include/replacements` ahead of the decompilation's `include` folder on the include path, it gets the port's header. The decompilation isn't changed.

This works because every header that includes one of the three is itself in `include/godhand/`. A compiler looks next to the including file first, so a header directly in `include/` would still get the decompilation's version.

If the decompilation adds a macro that the port doesn't have, `scripts/compile_report.py` names it in its result and counts the files that use it as failing.

## Registers

The registers are real state: 32 vectors, the accumulator, `Q` and the clipping flags. Values stay there from one macro to the next, and from one function to the next. `func_002A3930`, for example, uses a matrix that an earlier call left in `$vf4` to `$vf7`. Each thread has its own registers.

`$vf0` always holds (0, 0, 0, 1). Comments in the decompilation call storing it "zero-init", but the instruction sets `w` to 1.0, and so does the replacement.

Instructions take effect at once. On the PS2, `Q` and the clipping flags arrive a few cycles late. The game waits before it reads them, so the wait instructions do nothing here.

## Float arithmetic

The PS2 doesn't follow IEEE 754. The replacements apply its rules:

| | PS2 | IEEE 754 | Here |
|---|---|---|---|
| Result too large | Largest number, `0x7FFFFFFF` | Infinity | Largest finite number, `0x7F7FFFFF` |
| `x / 0`, also `0 / 0` | Largest number, with the sign of the division | Infinity or NaN | Largest finite number, same sign |
| Exponent 255 as input | An ordinary large number | Infinity or NaN | Largest finite number, same sign |
| Denormals | Zero | Small numbers | Zero |
| Rounding | Toward zero | To nearest | Toward zero |
| Square root of a negative number | Root of the absolute value | NaN | Root of the absolute value |
| Float to integer, out of range | Nearest integer that fits | Undefined in C | Nearest integer that fits |

The largest number is the one deliberate difference. The rest of the game is compiled to ordinary float code, which reads the PS2's `0x7FFFFFFF` as a NaN, and a NaN fails every comparison. The largest finite number behaves the way the game expects: it's larger than everything else, and multiplied by zero it gives zero. Only values of 2^128 and up are affected.

Loading, storing, moving, minimum and maximum never change a bit pattern, because the registers also carry integers.

These rules cover the instructions behind the macros. Ordinary float code in the game (`a * b` in C) also rounds toward zero and has no denormals, because the port [sets the processor to do that](translated-code.md#floats). But it does have infinities and NaNs.

## Where results can differ from the hardware

- **Last bit of a multiplication.** The hardware sometimes returns a product that is one unit too small in the last bit. When it does isn't documented. The replacement always returns the exact product, cut off.
- **Division and square root.** The replacements cut the result off, as documented. The hardware's last bit may differ.
- **Addition.** The hardware keeps only one bit of the smaller operand below the last bit of the larger one. Sony's rules don't mention it. The replacement does the same, based on how the hardware is known to behave.
- **Overflow inside a multiply-add.** The product is limited to the largest number and then added. The hardware may treat an overflowing product as final.
- **Square root of -0.** The FPU's `sqrt.s` gives -0 here, and VU0's `vsqrt` gives +0.
- **Upper fields after loading a scalar.** `VU0_LOAD_SCALAR` moves a 128-bit general register, whose upper half holds whatever was there before. The replacement sets `z` and `w` to 0. The game only uses `x`.
- **`$vi29`, the vector units' status.** `sceGsSyncPath` reads it to wait for VU1. It always reads as idle, because no microprogram runs on a second processor.

None of the replacements have been compared with a real PlayStation 2.

They're written to be correct and easy to check, not fast.
