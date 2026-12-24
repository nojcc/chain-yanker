# Chain Yanker

Chain Yanker is a port of God Hand (PlayStation 2), built on the [god-hand-decomp](https://github.com/LucasPicoli/god-hand-decomp) matching decompilation.

The game can't be played with it. The program opens a window, reads the keyboard and gamepads, and plays silence. It runs the game's own startup, main loop, task manager, file loading and pad code, but stops short of the title screen. A second program lists and extracts those files. The repository also holds stand-ins for the PlayStation 2 library functions the game calls, portable versions of the PlayStation 2's vector instructions and vector math library, a measurement of how much of the decompiled code compiles on a modern system, and a list of everything the game asks the PlayStation 2 for.

## Supported platforms

The port is cross-platform by design. macOS on Apple Silicon is the first supported platform. Code that depends on the operating system lives only in [`chain-yanker/platform/os`](chain-yanker/platform/os), and everything else goes through [SDL3](https://www.libsdl.org).

## You need your own copy of the game

This repository contains no game files: no code, models, textures, sounds or movies from the disc. The port needs files from your own copy of God Hand (NTSC-U, SLUS-21503). Building and testing don't. [BUILDING.md](docs/BUILDING.md#your-copy-of-the-game) explains how to set the folder.

## Building

See [docs/BUILDING.md](docs/BUILDING.md).

## Layout

| Path | Contents |
|---|---|
| `chain-yanker/` | The port: shared code in `src/`, the game's own code in `game/`, portable versions of PS2 hardware in `ps2/`, the window, input, audio, game files and PS2 library stand-ins in `platform/`, the program that lists and extracts files in `tools/` |
| `external/` | Third-party libraries, as git submodules |
| `god-hand-decomp/` | The decompilation, as a git submodule. The port never changes it |
| `scripts/` | The measurement and listing scripts, and one that tests the port with run-time checks |
| `tests/` | Tests for the scripts, the PS2 instructions, the vector math, the pad, and loading files from made-up archives |
| `docs/` | Build instructions and reports |

## Reports

- [Matched code that compiles](docs/compile-report.md): how much of the decompilation compiles for 64-bit ARM macOS, and why the rest doesn't.
- [VU0 and FPU instructions](docs/vu0.md): how the port replaces the decompilation's PS2 vector code, and where results can differ.
- [Game code](docs/game-code.md): how the port builds code from the decompilation, which functions it builds, and what 8-byte pointers break.
- [Platform calls](docs/platform-calls.md): the Sony, CRI and Capcom library functions the game calls, its hardware register accesses, VU1 microprograms and relocatable modules.
- [PS2 stand-ins](docs/stand-ins.md): what the port has in place of those functions, which signatures are confirmed, and which values are pointers.

## Licence

[MIT](LICENSE). The licence covers this repository's own code. It gives no rights to God Hand, which belongs to Capcom. The decompilation has its own [licence](https://github.com/LucasPicoli/god-hand-decomp/blob/main/LICENSE). SDL is under the [zlib licence](https://github.com/libsdl-org/SDL/blob/main/LICENSE.txt), which is compatible with MIT.
