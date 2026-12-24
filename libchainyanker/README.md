# libchainyanker

A library that stands in for the PlayStation 2, so that code written for it can run on other systems. It uses [SDL3](https://www.libsdl.org) for everything it needs from the system it runs on, and knows nothing of any game.

| Header | Provides |
|---|---|
| `chainyanker/os.h` | Threads and semaphores with the PS2's scheduling: one thread runs at a time, the highest priority first |
| `chainyanker/time.h` | The vertical blank, 59.94 times a second |
| `chainyanker/video.h` | A window that shows an image, at a whole-number scale when it fits |
| `chainyanker/input.h` | Two DualShock 2 pads, from a keyboard and gamepads |
| `chainyanker/audio.h` | Sound output, in blocks |
| `chainyanker/record.h` | A record of the calls to console functions that nothing provides yet |

The public headers use only the compiler's own types and include no system header, so they can be used next to code that declares its own.

The library doesn't declare any PS2 function. A program gives it a table of the ones its code calls, and has adapters that turn each into calls to the library, as `chain-yanker/bindings` does. Reading a game's files is up to the program too.

## Building

You need CMake 3.21 or newer, a C++20 compiler and the SDL submodule. The library is built as part of Chain Yanker, but doesn't need the rest of it:

```bash
cmake -G Ninja -S libchainyanker -B build/libchainyanker
cmake --build build/libchainyanker
ctest --test-dir build/libchainyanker
```

## The sample program

`chainyanker_sample` shows both pads, with a bar for how hard each button is pressed. It plays a tone while cross is held on the first one.

```bash
build/libchainyanker/sample/chainyanker_sample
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
