# Images

Most of the game's images are TIM2 files, Sony's image format for the PS2. `chain-yanker/game/image.cpp` reads them, and `Game_ShowImage` shows one in the window.

## The first image

The first image that the game loads is the font for its debug text. `FileBuf_init` loads the file into a buffer during the startup, before the first task runs. The port builds that function from the decompilation, then decodes the buffer and shows the whole font in the window, where it stays because nothing draws over it.

The PS2 game doesn't show the font like that. It copies the image to the graphics chip's memory and draws single letters from it when there's debug text. What a player sees first is a movie, then the title screen.

`func_0030D258`, which the startup calls just before, looks like it loads an image, but it fills the graphics chip's memory with zeros. The port has no such memory, so its version does nothing.

## The format

All numbers are little-endian. The layout comes from `func_0015E0A0` and `func_0015E2E0`, which upload a picture, and from `godhand/tim2.h` in the decompilation.

A file starts with:

| Offset | Size | Contents |
|---:|---:|---|
| 0x0 | 4 | `TIM2` |
| 0x4 | 1 | Version |
| 0x5 | 1 | 0 if the first picture starts at 0x10. Otherwise it starts at 0x80 |
| 0x6 | 2 | Number of pictures |

A picture starts with a header:

| Offset | Size | Contents |
|---:|---:|---|
| 0x00 | 4 | Size of the whole picture |
| 0x04 | 4 | Size of the palette |
| 0x08 | 4 | Size of the pixels |
| 0x0C | 2 | Size of the header |
| 0x0E | 2 | Number of colours |
| 0x13 | 1 | Type: 4 for 16 colours, 5 for 256 |
| 0x14 | 2 | Width |
| 0x16 | 2 | Height |
| 0x18 | 24 | Register values for the graphics chip, which the port doesn't use |

The pixels follow the header, and the palette follows the pixels.

- **Pixels** go from the top left along the rows. Each is the number of a colour in the palette. With 16 colours a byte holds two pixels, and the low half is the first.
- **Colours** are four bytes: red, green, blue and opacity. An opacity of 0x80 is fully opaque.
- **A palette of 256 colours** isn't in order. The chip reads it as rows of 16 colours but in blocks 8 wide and 2 high. In every 32 colours, the second and third group of 8 trade places. A palette of 16 is in order.

The decoder checks every size against the file's. It rejects a damaged file, and pictures without a palette, which the format allows.

## What's left

The game's other images, `.t32` files, aren't TIM2. They hold data already arranged for the graphics chip, and the port can't read them. Showing anything the way the game does also takes the chip's memory, the packets that game code sends to it, and the VU1 programs that draw the models. The port has none of these.
