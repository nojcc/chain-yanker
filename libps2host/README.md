# libps2host

A library that stands in for the PlayStation 2, so that code written for it can run on other systems. It uses [SDL3](https://www.libsdl.org) for everything it needs from the system it runs on, and knows nothing of any game, so any PS2 port can use it.

| Header | Provides |
|---|---|
| `ps2host/os.h` | Threads and semaphores with the PS2's scheduling: one thread runs at a time, the highest priority first |
| `ps2host/time.h` | The vertical blank, at the NTSC or the PAL rate |
| `ps2host/video.h` | A window that shows an image, at a whole-number scale when it fits, or a television picture |
| `ps2host/input.h` | Two DualShock 2 pads, from a keyboard and gamepads |
| `ps2host/graphics.h` | Part of the graphics chip: packets of images, sprites and triangles, drawn to 4 MB of video memory, and what the display shows of it |
| `ps2host/audio.h` | Sound output, in blocks |
| `ps2host/record.h` | A record of the calls to console functions that nothing provides yet |

The public headers use only the compiler's own types and include no system header, so they can be used next to code that declares its own.

The library doesn't declare any PS2 function. A program gives it a table of the ones its code calls, and has adapters that turn each into calls to the library. Reading a game's files is up to the program too.

## Graphics

`SendChain` follows a chain of packets as the DMA controller, VIF1 and the GIF do. `SendPacket` sends one packet to the GIF, and `WriteRegister` writes one register. A program first registers the memory that its packets are in with `AddMemory`, because packets hold the console's addresses and those are too small for a pointer. `WriteDisplayRegister` writes the registers that choose what a television would show, and `ShowDisplay` shows that in the window.

| | Supported | Not yet |
|---|---|---|
| Copying images | To video memory, in 32, 8 and 4 bits a pixel | From it or inside it, and other formats |
| Shapes | Sprites, flat or textured. Triangles, strips and fans in one colour | Points and lines. Triangles with a texture or a colour for each corner |
| Textures | 32, 8 and 4 bits a pixel, with 32-bit palettes. Modulated or as they are, repeating or not | Smoothing, mipmaps, highlights, fog |
| Pixels | The tests of opacity and depth, the area to draw in, the mask of bits to keep, blending | Dithering, the test of the opacity in the picture |
| Buffers | 32-bit colour, 32-bit depth and one kind of 16-bit depth | Other formats |
| Display | One picture, in 32 or 24 bits | Two on top of each other, and other formats |
| Vector unit 1 | | Everything. A chain that uses it stops there |

Everything is drawn on the processor, when the packet is sent. Something that isn't supported is usually logged the first time it comes up. The tests use packets and values worked out by hand. Nothing has been compared with a console.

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
