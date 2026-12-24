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

## Textures in layouts

The game's other images, `.t32` files and the textures in layouts, aren't TIM2. They hold data already arranged for the graphics chip. `func_0015DDF8` makes the packet that copies one to video memory:

| Offset | Size | Contents |
|---:|---:|---|
| 0x00 | 4 | Flags. The top bit is set in memory once the offsets below have become addresses |
| 0x08 | 4 | Offset of the list of images |
| 0x0C | 4 | Offset of the list of palettes |
| 0x10 | 2 | Number of images |
| 0x12 | 2 | Number of palettes |
| 0x20 | 8 | The chip's register for textures, TEX0, without the places in video memory |

Each list has 16 bytes per item, with the offset of the data at 0x4, counted from the start of the list. The data starts with a tag for the chip, then the four registers that describe the copy, 16 bytes each, then a tag for the pixels at 0x50. The pixels follow at 0x60. Only the first image and palette are used.

The port draws the ones in the title screen's layout. It doesn't load the `.t32` files yet, and doesn't check a texture's offsets.

## Layouts

A layout file is a pack of two parts: the layouts, and the textures that they use. Both are packs too. A pack starts with the number of items, then has the offset of each item from the start of the pack, 4 bytes each, then a tag of 4 bytes for each.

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
