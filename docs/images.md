# Images

Most of the game's images are TIM2 files, Sony's image format for the PS2. `func_0015E0A0` makes the packets that copy one to video memory, and `Game_LoadTexture` in `chain-yanker/game/draw.c` checks a file, runs that function and sends the packets.

## The first image

The first image that the game loads is the font for its [debug text](game-code.md#debug-text). `FileBuf_init` loads the file into a buffer during the startup, before the first task runs. It's 256 by 24 pixels in 16 colours, with 8 by 8 pixels for each character.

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
| 0x18 | 8 | The chip's register for textures, TEX0. The game keeps the size and the way to apply colours from it, and sets the rest |
| 0x20 | 16 | Values for other registers, which nothing in the port uses |

The pixels follow the header, and the palette follows the pixels.

- **Pixels** go from the top left along the rows. Each is the number of a colour in the palette. With 16 colours a byte holds two pixels, and the low half is the first.
- **Colours** are four bytes: red, green, blue and opacity. An opacity of 0x80 is fully opaque.
- **A palette of 256 colours** isn't in order. The chip reads it as rows of 16 colours but in blocks 8 wide and 2 high. In every 32 colours, the second and third group of 8 trade places. A palette of 16 is in order.

`Game_LoadTexture` checks the type and every size against the file's, because the game's code doesn't. It rejects a damaged file, and pictures without a palette, which the format allows.

## Other images

The game's other images, `.t32` files, aren't TIM2. They hold data already arranged for the graphics chip, and the port can't load them yet.
