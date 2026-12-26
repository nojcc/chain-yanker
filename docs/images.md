# Images

The game has three kinds of image. On the PS2, `func_00151630` tells them apart, and a function for each copies it to video memory:

| Kind | Function on the PS2 |
|---|---|
| [TIM2](#the-format), Sony's image format for the PS2 | `func_0015E0A0` |
| [TIM2 with arranged pixels](#arranged-pixels) | `func_0015E2E0` |
| [T32](#t32-textures) | `func_0015DDF8` |

## In the port

The port has no video memory, so it has none of these functions. `ReadTexture` in `chain-yanker/copy/contents.h` checks a file and finds its parts, and `UnpackTexture` turns them into rows of colours, for a texture of [libps2host](../libps2host/README.md#drawing).

`Draw_FindTexture` in `chain-yanker/bindings/drawing.cpp` does that for the files that the game draws with:

- **When.** The game can change a file in memory, or load another one to the same place. So a texture belongs to what is in the file, which is checked once for each picture that uses it. A file that has been drawn before isn't unpacked again, unless nothing has used it for more than 10 pictures.
- **Size.** On the PS2 a texture's width and height are powers of two, and a place in it is a part of that size. An image with another size, such as the font, is in the top left corner of a larger texture.
- **Damaged files.** What would be drawn with one is left out. The first time that happens is logged.

## The first image

The first image that the game loads is the font for its [debug text](game-code.md#debug-text). `FileBuf_init` loads the file into a buffer during the startup, before the first task runs. Each character has 8 by 8 pixels.

## The format

All numbers are little-endian. The layout comes from `func_0015E0A0` and `func_0015E2E0`, and from `godhand/tim2.h` in the decompilation.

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
| 0x18 | 8 | The graphics chip's register for textures, TEX0. The port doesn't use it. It always multiplies a texture's colours by those of the shape |
| 0x20 | 16 | Values for other registers, which the port doesn't use either |

The pixels follow the header, and the palette follows the pixels.

- **Pixels** go from the top left along the rows. Each is the number of a colour in the palette. With 16 colours a byte holds two pixels, and the low half is the first.
- **Colours** are four bytes: red, green, blue and opacity. An opacity of 0x80 is fully opaque.
- **A palette of 256 colours** isn't in order. The chip reads it as rows of 16 colours but in blocks 8 wide and 2 high. In every 32 colours, the second and third group of 8 trade places. A palette of 16 is in order.

`ReadTexture` checks the type and every size against the file's, which the original doesn't. It rejects a damaged file, and pictures without a palette, which the format allows.

## Arranged pixels

The chip keeps pixels of 4 and 8 bits in an order of its own. Some files hold them in that order, as rows of words with 32 bits. They have the headers above, with two differences: the fourth letter of the format's name is a 3, and the byte at 0x5 is a 6. The first picture always starts at 0x10.

The words are half as many across as the pixels. With 256 colours there are half as many rows, and with 16 a quarter. They're divided like this:

- **Pages** have 64 by 32 words, for 128 by 64 pixels of 8 bits or 128 by 128 of 4 bits. They go from the top left along the rows. The port only reads images that are made of whole pages.
- **Blocks** have 8 by 8 words, for 16 by 16 pixels or 32 by 16. With 8 bits, the blocks of a page are in the same order as their words. With 4 bits, those that are next to each other in the image are below each other in the words.
- In a block, two rows of words hold four rows of pixels, and each word has some from all four.

`UnpackTexture` finds the place of each pixel. A file can have fewer pages than its image, and the missing pixels are transparent.

## T32 textures

These hold everything that the chip needs, in the form of packets for it. One can have several pictures, which are copied together:

| Offset | Size | Contents |
|---:|---:|---|
| 0x00 | 4 | Number of pictures. On the PS2, the top bit is set in memory once the offsets below have become addresses. The port leaves them as they are |
| 0x04 | 4 | Width and height of the copy, 2 bytes each |
| 0x08 | 4 | Offset of the list of copies of pixels |
| 0x0C | 4 | Offset of the list of palettes |
| 0x10 | 2 | Number of copies of pixels |
| 0x12 | 2 | Number of palettes, one for each picture |
| 0x20 | 24 each | For each picture, the chip's register for textures, TEX0, without the places in video memory. The port reads its format, width and height, and doesn't use the other 16 bytes |

Each list has 16 bytes per item, with the offset of the data at 0x4, counted from the start of the list. The data starts with a tag for the chip, then the four registers that describe the copy, 16 bytes each, then a tag for the pixels at 0x50. The pixels follow at 0x60, in [the chip's order](#arranged-pixels). A palette has 256 colours, even if the pixels only have numbers for 16.

The port draws with the first picture and its palette, as the original's `func_0015DDF8` does.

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
| 0x58 | 1 | The [list](game-code.md#drawing) that it goes in |
| 0x59 | 1 | Its level, from -4 at the back to 4 at the front |
| 0x5A | 2 | Its place in the list |
| 0x60 | 4 | How far everything is scaled from the middle of the screen |
| 0x66 | 1 | What it is: 0 for a picture. Others are sprites, text, windows and icons |
| 0x70 | 0x270 | Its animations |
