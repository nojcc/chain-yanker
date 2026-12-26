# libps2host

A library that stands in for the PlayStation 2, so that code written for it can run on other systems. It uses [SDL3](https://www.libsdl.org) for everything it needs from the system it runs on, and [libmpeg2](https://github.com/ittiam-systems/libmpeg2) to decode video. It knows nothing of any game, so any PS2 port can use it.

| Header | Provides |
|---|---|
| `ps2host/os.h` | Threads and semaphores with the PS2's scheduling: one thread runs at a time, the highest priority first |
| `ps2host/time.h` | The vertical blank, at the NTSC or the PAL rate |
| `ps2host/video.h` | A window that shows an image, at a whole-number scale when it fits, or a television picture. The settings of the renderer |
| `ps2host/drawing.h` | Pictures made of triangles with textures, drawn by a graphics card or the processor |
| `ps2host/input.h` | Two DualShock 2 pads, from a keyboard and gamepads |
| `ps2host/audio.h` | Sound output, from a function that makes blocks, from streams of samples that a program writes ahead, and from 48 voices that play short sounds |
| `ps2host/mpeg.h` | MPEG-2 video: pictures from a stream, and their conversion to colours |
| `ps2host/memory_card.h` | Two memory cards, which are folders of plain files |
| `ps2host/memory.h` | The console's memory as one block, in which an address on the console is an offset. A table of functions by their address |
| `ps2host/rounding.h` | The way the console rounds floats, for the code that needs it |
| `ps2host/record.h` | A record of the calls to console functions that nothing provides yet |

The public headers use only the compiler's own types and include no system header, so they can be used next to code that declares its own.

The library doesn't declare any PS2 function. A program gives it a table of the ones its code calls, and has adapters that turn each into calls to the library. Reading a game's files is up to the program too.

## Memory

The data of a PS2 program is full of 4-byte addresses, and so are its structures. A pointer on a 64-bit system doesn't fit in them. `OpenMemory` makes a block of 4 GB, always at the same place, that is laid out like the console's memory, so an address on the console is an offset into it. Structures keep the console's layout, and a program can use a file as it was on the disc.

Only the console's main memory can be used. A program can ask for more of it than the console has, and add other parts with `AddMemory`, for example for its own data. A wild pointer stops the program, as it does with the host's pointers.

- **Functions** aren't in the block. `AddFunction` puts one of the host's functions at an address, and `Ps2Host_GetFunction` finds it for code that keeps the addresses of functions.
- **Variables** whose address goes into a structure have to be in the block too. A thread can have a second stack there: `SetStack` says where, and `Ps2Host_EnterFrame` and `Ps2Host_LeaveFrame` take room on it and give it back.
- **C++** code can use `Pointer<T>`, a pointer in 4 bytes that converts to and from `T*`, and `Local<T>`, a variable on that stack.

A program doesn't have to use the block. `src/memory/pages_posix.cpp` has what depends on the system, for macOS and Linux. Windows would need its own version.

## Rounding

The console's processor cuts off the part of a result that doesn't fit in a `float`, and takes numbers that are too small for an ordinary exponent as 0. `ConsoleRounding` sets the calling thread's processor to do the same for as long as it exists, and `HostRounding` sets it back, for example to call the host's libraries. There are functions for C too. Code that uses them has to be built with `-frounding-math`.

The console has no infinities, and the host still does. It has instructions for `float` only, so a program that uses `double` should go back to `HostRounding` for that.

It works on 64-bit ARM and x86 processors.

## Drawing

`StartPicture` starts a picture, `DrawShape` and `DrawMesh` draw triangles in it, and `ShowPicture` shows it in the window. This takes the place of the console's graphics chip without being like it: a program's drawing code calls these functions instead of making packets for the chip.

| | Supported | Not yet |
|---|---|---|
| Shapes | Strips of triangles, with a depth, a colour and a place in a texture for each corner | Lines and points |
| Meshes | Triangles in a space of their own, with a matrix, a colour and fog for all of them. Those of a character also have up to 80 bones and three lights | Lights on a mesh without bones |
| Textures | 32-bit colours, smoothed or not, repeating or not | Pictures that were drawn before, smaller copies for what is far away |
| Pixels | Colours that replace what is there, mix with it, add to it, take away from it or make it brighter. Tests of opacity and depth | |

A shape's corners are places in the picture. They're for what a program works out anew for each picture, such as menus. A mesh stays the same from one picture to the next, like the scenery of a level, so `MakeMesh` takes its corners once, and a graphics card keeps them. For each picture, `DrawMesh` gets a matrix that turns the mesh's places into places in the picture, with a distance to divide them by. What is too near or too far away is cut off, and triangles that face away can be left out.

A mesh that bends, like a character, says for each corner which way its surface faces, and up to three bones that move it, with a share for each. `DrawMesh` then gets a matrix for every bone, and up to three lights with a direction each, besides the light that comes from everywhere. The console works these out in its vector unit, from a program that comes with each game. Here a graphics card's shader does it, or the processor.

The colours of a mesh follow its surface, as its texture does. The console changes them evenly across the picture instead, so a colour between two corners at different distances can differ a little.

`SetVideo` chooses what draws, before `OpenWindow`:

- **A graphics card**, if there is one that can do it.
- **The processor** if there isn't, and in a program that runs headless, unless that asks for the card. It's slow in high resolutions.

Both can draw in up to 4 times the resolution that a program asks for, and in every shape from 4 by 3 to 4 by 1. The places in a picture stay the same: a wider one has more on both sides of them.

What becomes of a pixel comes from one file, `src/drawing/pixel.h`, which is compiled both as C++ and as part of the shaders. A graphics card mixes colours by itself, except for two of the blends, and where an opacity is above full, as the console's data allows. There the shader reads the pixel that is already in the picture. The tests have values worked out by hand for both, and compare the two on random shapes and meshes: colours can be a level off, and at the edge of a shape or of a texture's pixel a card can round to the other side.

Reading the pixel that is already there needs Metal: SDL has no way to do that with Vulkan or Direct3D. Other systems draw on the processor. The shaders are compiled when the window opens.

## Sound

`DecodeSound` turns a sound in the console's compressed format into plain samples, once. 48 voices play such sounds, as many as the console has. Each has a rate in samples a second, an envelope and a volume on each side. There's no copy of the console's sound processor behind them, so no registers and no sound memory: a program keeps its sounds, and frees them with `FreeSound`.

| | Supported | Not yet |
|---|---|---|
| Sounds | The console's compressed format, with an end or a part that repeats | |
| Voices | Any rate up to 192000, smoothing between samples, attack, decay, sustain and release | Noise, volumes that slide by themselves, one voice changing another's pitch |
| Effects | | Reverb |

- **The format** follows [public documentation](https://psx-spx.consoledev.net/soundprocessingunitspu/) of the first PlayStation's sound processor, which uses the same one. Each sample builds on the two before it, so a part that repeats can sound different the second time. It's decoded until it stays the same.
- **An envelope** says how much the level changes in a second. `ReadEnvelope` works that out from the two words that describe one in the console's formats, which the same documentation explains. The console moves a level in whole steps, and the library in fractions, so a sound can differ by about 1 level of 32768.
- **Smoothing** weighs the four samples around a place with a bell curve. The console has a table for that. The weights differ from the table's by less than 1% of the full scale.

Changes to a voice take effect at the next block of 256 samples, about 5 ms.

## Video

A program adds the data of a video stream with `AddMpegData`, in pieces of any size, and takes the pictures from `GetMpegPicture` in the order that they're shown. `ConvertMpegPicture` converts one to the colours that a texture has. The container that a stream is in, its sound, and when to show a picture are up to the program.

| | Supported | Not yet |
|---|---|---|
| Video | MPEG-2 with progressive pictures and 4:2:0 colour, from 16 by 16 to 4096 by 2160 pixels, in even numbers | Interlaced video. It's decoded, but hasn't been tested, and each picture has both fields |
| Colours | The conversion of ITU-R BT.601 | |

A graphics card isn't involved. Decoding uses the thread that asks for a picture, and the plain C functions of libmpeg2, so it's the same on every system.

The tests write made-up video, and compare every pixel with what the standard's formulas give. They allow a difference of 1, because the standard lets decoders round differently. The console's image processor may round differently too, and [public documentation](https://psi-rockin.github.io/ps2tek/) of it doesn't give its exact conversion of colours.

## Memory cards

`SetMemoryCardFolder` says where the two cards are. Each is a folder of plain files on the host, so saves can be copied and backed up. The other functions return what the console's library does, with the same limits and error numbers.

| | Supported | Not yet |
|---|---|---|
| Files | Reading, writing, making, renaming and deleting files and folders. Lists with patterns. The space that's left | Setting attributes and times. Names that Windows keeps for itself, such as `CON` |
| Cards | Two of 8 MB, which are always there. Formatting and unformatting | Taking a card out, Multitaps, the first PlayStation's cards |

What's written to a file is saved all at once when the file is closed. A program that stops before that leaves the old save as it was.

These things differ from a console's cards:

- Lists are in the order of the names, not of when files were made.
- Names that differ only in upper and lower case are the same on a host where that's so, as on macOS and Windows.
- A file counts as made again whenever it's saved.
- A card is formatted again when the program starts, even if it was left unformatted.

## Building

You need CMake 3.21 or newer, a C++20 compiler and SDL 3.4 or newer. To use the library in a program, add SDL3 and then this folder with `add_subdirectory`, and link to `libps2host`. The library builds libmpeg2 from `../external/mpeg2`, unless there is already a target named `mpeg2`. To build it by itself with an installed SDL3:

```bash
cmake -S . -B build -DSDL3_ROOT=path/to/sdl3
cmake --build build
ctest --test-dir build
```

## The sample program

`ps2host_sample` shows both pads, with a bar for how hard each button is pressed. It plays a tone while cross is held on the first one. L1 turns on a gamepad's small motor, and L2 its big one, as strong as it's pressed.

```bash
build/sample/ps2host_sample
```

| DualShock 2 | Keyboard | Gamepad |
|---|---|---|
| D-pad | Arrow keys | D-pad |
| Left stick | W, A, S, D | Left stick |
| Right stick | T, F, G, H | Right stick |
| Triangle, circle, cross, square | I, L, K, J | Top, right, bottom, left button |
| L1, R1 | Q, E | Shoulder buttons |
| L2, R2 | 1, 3 | Triggers |
| L3, R3 | 2, 4 | Stick clicks |
| Start, select | Return, Backspace | Start, back |

## License

[MIT](LICENSE). libmpeg2 is under the [Apache License 2.0](https://github.com/ittiam-systems/libmpeg2/blob/main/LICENSE): a program that contains it has to come with its `LICENSE` and `NOTICE`.
