# libps2host

A library that stands in for the PlayStation 2, so that code written for it can run on other systems. It uses [SDL3](https://www.libsdl.org) for everything it needs from the system it runs on, and knows nothing of any game, so any PS2 port can use it.

| Header | Provides |
|---|---|
| `ps2host/os.h` | Threads and semaphores with the PS2's scheduling: one thread runs at a time, the highest priority first |
| `ps2host/time.h` | The vertical blank, at the NTSC or the PAL rate |
| `ps2host/video.h` | A window that shows an image, at a whole-number scale when it fits, or a television picture. The settings of the renderer |
| `ps2host/input.h` | Two DualShock 2 pads, from a keyboard and gamepads |
| `ps2host/graphics.h` | Part of the graphics chip: packets of images, sprites and triangles, drawn to 4 MB of video memory, and what the display shows of it. The programs of vector unit 1 that make packets |
| `ps2host/audio.h` | Sound output, from a function that makes blocks, from streams of samples that a program writes ahead, and from the sound processor's voices |
| `ps2host/record.h` | A record of the calls to console functions that nothing provides yet |

The public headers use only the compiler's own types and include no system header, so they can be used next to code that declares its own.

The library doesn't declare any PS2 function. A program gives it a table of the ones its code calls, and has adapters that turn each into calls to the library. Reading a game's files is up to the program too.

## Graphics

`SendChain` follows a chain of packets as the DMA controller, VIF1 and the GIF do. `SendPacket` sends one packet to the GIF, and `WriteRegister` writes one register. `ReadImage` takes an image that the registers say to copy out of video memory. A program first registers the memory that its packets are in with `AddMemory`, because packets hold the console's addresses and those are too small for a pointer. `WriteDisplayRegister` writes the registers that choose what a television would show, and `ShowDisplay` shows that in the window.

| | Supported | Not yet |
|---|---|---|
| Copying images | To video memory, out of it and inside it, in every format | |
| Shapes | Points, lines, triangles and sprites, with strips and fans, textured or not. One colour, or one for each corner. Fog | Smoothed edges |
| Textures | In every format, with 32-bit palettes. Modulated or as they are, repeating or not, whole or in part, smoothed or not | Mipmaps, highlights, 16-bit palettes |
| Pixels | The tests of depth and of both opacities, the area to draw in, the mask of bits to keep, blending | Dithering |
| Buffers | Colour and depth in 32, 24 and both kinds of 16 bits | |
| Display | One picture | Two on top of each other |
| Vector unit 1 | Unpacking data into its memory, and running programs, which can send packets | Instructions about the status flags |

Something that isn't supported is usually logged the first time it comes up. The tests use packets and values worked out by hand. Nothing has been compared with a console. Public documentation doesn't say which pixels a line covers, or how a colour between two corners is rounded, so those may differ by a pixel or a level.

### Vector unit 1

Codes in a chain unpack data into the unit's memory, load programs and start them. A program runs to its end before the chain goes on, and the packets it sends are drawn at once. So the codes that wait for something never have to.

Programs rely on when results arrive. An instruction waits for a register that isn't ready. A quotient or a flag that it reads too early is the one from before, and programs make use of that. The library follows [public documentation](https://israpps.github.io/ps2tek/PS2/VU/Pipelining.html) of the timing. It works that out once for each part of a program, so running the same program again takes less time.

As on the console, results are cut off instead of rounded, and there are no infinities. These things differ:

- The largest number is half of the console's.
- Sines, angles and powers come from the system's own functions, not from the console's short series.
- A result that is far too small sets the flag for 0, but not the one for being too small.

### Renderers

`SetVideo` chooses what draws, before `OpenWindow`:

- **The processor** draws each shape when its packet is sent. It's the reference, and what a program without a window uses.
- **A graphics card** draws shapes together, when a picture is shown or something needs the result. It can draw in 2, 3 or 4 times the console's resolution, and in more pixels across for a picture that is wider than 4 by 3.

Packets use the console's coordinates whatever the settings are. What a pixel's colour is comes from one file, `src/graphics/pixel.h`, which is compiled both as C++ and as the shader. The shader reads the pixel that is already there, so it does all of the console's blending itself, and the arithmetic is the same: at the console's resolution both draw the same bytes. At a higher one, a pixel at the console's own place still has the same colour, unless its texture is a picture that was itself drawn with more pixels.

Video memory is always in the console's format and resolution. The graphics card has its own copy of each buffer that it draws to, and the library keeps track of which of the two is newer for each 8 KB page. When a drawn buffer is used as a texture, its extra pixels are used too if both are in 32 bits, or if the texture is its opacity as the numbers of a palette. Otherwise the buffer is copied to video memory in the console's resolution first, and what is then drawn from it has no more detail than on the console. That happens when a program:

- reads a drawn buffer in any other format, for example the halves of its pixels as 16-bit ones, or depth as colour
- draws to a buffer that it reads at the same time
- draws to memory in one format that was drawn to in another
- copies an image out of the buffer or inside video memory, or reads the memory itself

Each of these also makes the processor wait for the graphics card.

A shader that reads the pixel that is already there needs Metal: SDL has no way to do that with Vulkan or Direct3D. Other systems draw on the processor. The shader is compiled when the window opens, and needs macOS 15 to be exact.

## Sound

The sound processor's 48 voices play compressed samples from its 2 MB of memory, which a program fills with `WriteSoundMemory`. Each voice has a pitch, an envelope and a volume on each side.

| | Supported | Not yet |
|---|---|---|
| Voices | Samples that end or repeat, pitch, smoothing between samples, attack, decay, sustain and release | Noise, volumes that slide by themselves, one voice changing another's pitch |
| Effects | | Reverb |

Decoding, envelopes and smoothing follow [public documentation](https://psx-spx.consoledev.net/soundprocessingunitspu/) of the first PlayStation's sound processor, whose voices work the same way. The weights of the smoothing come from a formula, a bell curve, instead of the console's table. They differ from the table's by less than 1% of the full scale. Changes to a voice take effect at the next block of 256 samples, about 5 ms.

## Building

You need CMake 3.21 or newer, a C++20 compiler and SDL 3.4 or newer. To use the library in a program, add SDL3 and then this folder with `add_subdirectory`, and link to `libps2host`. To build it by itself with an installed SDL3:

```bash
cmake -S . -B build -DSDL3_ROOT=path/to/sdl3
cmake --build build
ctest --test-dir build
```

## The sample program

`ps2host_sample` shows both pads, with a bar for how hard each button is pressed. It plays a tone while cross is held on the first one.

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

## Licence

[MIT](LICENSE).
