# Images

The game has three kinds of image. `func_00151630` tells them apart, and a function for each makes the packets that copy it to video memory:

| Kind | Function |
|---|---|
| [TIM2](#the-format), Sony's image format for the PS2 | `func_0015E0A0` |
| [TIM2 with arranged pixels](#arranged-pixels) | `func_0015E2E0` |
| [T32](#t32-textures) | `func_0015DDF8` |

`Game_LoadTexture` in `chain-yanker/game/draw.c` checks a file, runs the function for its kind and sends the packets.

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

## Arranged pixels

The chip keeps pixels of 4 and 8 bits in an order of its own. Some files hold them in that order, to copy as pixels of 32 bits. They have the headers above, with two differences: the fourth letter of the format's name is a 3, and the byte at 0x5 is a 6. The first picture always starts at 0x10.

The copy is half as wide as the picture. With 256 colours it has half as many rows, and with 16 a quarter.

## T32 textures

These hold everything for the chip, the packets included. One can have several pictures, which are copied together:

| Offset | Size | Contents |
|---:|---:|---|
| 0x00 | 4 | Number of pictures. The top bit is set in memory once the offsets below have become addresses |
| 0x04 | 4 | Width and height of the copy, 2 bytes each |
| 0x08 | 4 | Offset of the list of copies of pixels |
| 0x0C | 4 | Offset of the list of palettes |
| 0x10 | 2 | Number of copies of pixels |
| 0x12 | 2 | Number of palettes, one for each picture |
| 0x20 | 24 each | For each picture, the chip's register for textures, TEX0, without the places in video memory. The port doesn't use the other 16 bytes |

Each list has 16 bytes per item, with the offset of the data at 0x4, counted from the start of the list. The data starts with a tag for the chip, then the four registers that describe the copy, 16 bytes each, then a tag for the pixels at 0x50. The pixels follow at 0x60, in the chip's order.

`func_0015DDF8` only uses the first picture and its palette. It turns the offsets into addresses, so `Game_LoadTexture` can load a file only once for each time it's read.

## Packs of textures

| Offset | Size | Contents |
|---:|---:|---|
| 0x04 | 4 | Number of textures |
| 0x10 | 4 each | Offset of each texture |
| The next multiple of 8 | 8 each | A number for each texture, which `func_00152340` finds it by |

`ReadTexturePack` in `chain-yanker/copy/contents.h` reads the sizes of its textures. The game's functions for these packs aren't in the port yet.

## Layouts

A layout file is a [pack](formats.md#packs) of two parts: the layouts, and the textures that they use. Both are packs too.

A layout starts with the letters `IDP` and a 0, then the number of pictures. The pictures start at 0x10, with 0x2E0 bytes each:

| Offset | Size | Contents |
|---:|---:|---|
| 0x01 | 1 | The picture's place in the family tree |
| 0x02 | 1 | The place of the one it follows, or -1 |
| 0x03 | 1 | Its number |
| 0x04 | 4 | Flags |
| 0x08 | 8 | Where it is, across and down |
| 0x14 | 8 | Its width and height |
| 0x24 | 4 | Its angle |
| 0x28 | 8 | How many times as wide and high it's drawn |
| 0x40 | 16 | The part of the texture it shows, from 0 to 1: left, top, right and bottom |
| 0x50 | 4 | Its colour and opacity |
| 0x54 | 1 | What is at its place: 0 for the middle, then the corners: top left, top right, bottom left, bottom right |
| 0x55 | 1 | Which file its texture is in |
| 0x56 | 1 | The number of the texture |
| 0x58 | 1 | The list that its packet goes in |
| 0x59 | 1 | Its level, from -4 at the back to 4 at the front |
| 0x5A | 2 | Its place in the list |
| 0x60 | 4 | How far everything is scaled from the middle of the screen |
| 0x66 | 1 | What it is: 0 for a picture. Others are sprites, text, windows and icons |
| 0x70 | 0x270 | Its animations |
