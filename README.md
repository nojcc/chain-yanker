# Chain Yanker

Chain Yanker is a WIP port of God Hand (PlayStation 2), built on the [god-hand-decomp](https://github.com/LucasPicoli/god-hand-decomp) matching decompilation.

The game can't be played with it. The port only has code of the game that the decompilation has matching C for, apart from five functions that were handwritten assembly, and some functions that the game needs to start have none yet. So the program reads your copy of the game, names [those functions](docs/waiting.md), and ends. What is there of the game's code is built and tested, and so are the port's own replacements for the PlayStation 2's drawing, sound, video, pads, files, memory cards and threads. A second program lists and extracts the game's files. The repository also holds stand-ins for the PlayStation 2 library functions the game calls, portable versions of the PlayStation 2's vector instructions and vector math library, a measurement of how much of the decompiled code compiles on a modern system, and a list of everything the game asks the PlayStation 2 for.

## Supported platforms

The port is cross-platform by design. macOS on Apple Silicon is the first supported platform. Code that depends on the operating system lives only in [`chain-yanker/platform`](chain-yanker/platform). The window, input, sound and threads come from [libps2host](libps2host/README.md), a library that stands in for the PlayStation 2 and uses [SDL3](https://www.libsdl.org) and, for video, [libmpeg2](https://github.com/ittiam-systems/libmpeg2).

## You need your own copy of the game

This repository contains no game files and no data from them: no models, textures, sounds, movies, tables or text. The port reads all of that from your copy when it runs. The port needs files from your own copy of God Hand (NTSC-U, SLUS-21503). Building and testing don't. [BUILDING.md](docs/BUILDING.md#your-copy-of-the-game) explains how to set where it is: an `.iso` image, or a folder with the files.

## Building

See [docs/BUILDING.md](docs/BUILDING.md).

## Layout

| Path | Contents |
|---|---|
| `libps2host/` | The library that stands in for the PlayStation 2: threads, time, the window, drawing, the pads, memory cards, sound, video, and a record of calls to functions that do nothing yet. It knows nothing of the game |
| `chain-yanker/` | The port: the program in `src/`, the game's own code in `game/`, the PS2 functions the game calls in `bindings/`, the reader of your copy in `copy/`, portable versions of PS2 hardware in `ps2/`, code for each operating system in `platform/`, the program that lists and extracts files in `tools/` |
| `external/` | Third-party libraries, as git submodules, and `mpeg2/`, which builds one of them for the port |
| `god-hand-decomp/` | The decompilation, as a git submodule. The port never changes it |
| `scripts/` | The script that translates the game's code for the build, the measurement and listing scripts, and one that tests the port with run-time checks |
| `cmake/` | The part of the build that runs the translation |
| `tests/` | Tests for the scripts, the translated code, the PS2 instructions, the vector math, the pads, memory cards, sound, movies, and the game's code, on small made-up games |
| `docs/` | Build instructions and reports |

## Reports

- [Matched code that compiles](docs/compile-report.md): how much of the decompilation compiles with 4-byte pointers, and why the rest doesn't.
- [VU0 and FPU instructions](docs/vu0.md): how the port replaces the decompilation's PS2 vector code, and where results can differ.
- [Game code](docs/game-code.md): how the port runs the game's code, how it builds it, and which functions come from the decompilation.
- [What the port waits for](docs/waiting.md): the functions that the decompilation has no matching C for yet, by the part of the game that needs them.
- [Handwritten assembly](docs/handwritten.md): the five functions that were assembly in the original, which the port translates.
- [Functions left empty](docs/left-out.md): what the game's code calls and the port doesn't have yet, by what it's for.
- [Translated code](docs/translated-code.md): how the game's code keeps the PS2's 4-byte pointers on a 64-bit system.
- [File formats](docs/formats.md): the game's packs, models and motions.
- [Images](docs/images.md): the formats of the game's images and layouts.
- [Sound](docs/sound.md): the formats of the game's music and sound effects, and what replaces its sound driver.
- [Movies](docs/movies.md): how the game plays its movies, their format, and how picture and sound stay together.
- [Platform calls](docs/platform-calls.md): the Sony, CRI and Capcom library functions the game calls, its hardware register accesses, VU1 microprograms and relocatable modules.
- [PS2 stand-ins](docs/stand-ins.md): what the port has in place of those functions, which signatures are confirmed, and which values are pointers.

## License

[MIT](LICENSE). The license covers this repository's own code. It gives no rights to God Hand, which belongs to Capcom. The decompilation has its own [license](https://github.com/LucasPicoli/god-hand-decomp/blob/main/LICENSE). SDL is under the [zlib license](https://github.com/libsdl-org/SDL/blob/main/LICENSE.txt), which is compatible with MIT.

The port uses [libmpeg2](https://github.com/ittiam-systems/libmpeg2) by Ittiam Systems to decode video, under the [Apache License 2.0](https://github.com/ittiam-systems/libmpeg2/blob/main/LICENSE). The build puts that license and the library's [notice](https://github.com/ittiam-systems/libmpeg2/blob/main/NOTICE) in `licenses/libmpeg2`, next to the program. They have to go along with every copy of the program.
