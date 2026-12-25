# Sound

## ADX

The game's music is in ADX, a format by CRI. `bindings/adx.c` in `chain-yanker` decodes it. It's written for the port, and its results are the same as those of the function in the game's program that decodes blocks.

A file has a header, blocks of sound, and a mark that ends it. Numbers have their highest byte first.

| Offset | Size | What it is |
|---|---:|---|
| 0x00 | 2 | 0x8000 |
| 0x02 | 2 | Where the blocks start, less 4. The 6 bytes before them are `(c)CRI` |
| 0x04 | 1 | The kind of file: 3 |
| 0x05 | 1 | The size of a block: 18 |
| 0x06 | 1 | The bits of a sample: 4 |
| 0x07 | 1 | The number of channels |
| 0x08 | 4 | Samples a second |
| 0x0C | 4 | Samples in each channel |
| 0x10 | 2 | The cutoff, a frequency that the two factors below depend on |
| 0x12 | 1 | The version: 4 |
| 0x13 | 1 | 8 if the file is scrambled |
| 0x24 | 4 | Not 0 if the sound repeats |
| 0x28 | 4 | The sample it goes back to |
| 0x2C | 4 | Where that is in the file |
| 0x30 | 4 | The sample after the last one that repeats |
| 0x34 | 4 | Where that is in the file |

The decoder takes only these values for the kind, the sizes and the version. The last five are only there if the header is long enough.

**A block** holds 32 samples of one channel: 2 bytes for the scale, less 1, then 4 bits with a sign for each sample. Channels take turns. A scale with its highest bit set ends the file.

**A sample** is its bits times the scale, plus a guess from the last two samples: the first times one factor and the second times the other, divided by 4096 and rounded down. It's cut off at 16 bits. The factors come from the cutoff and the rate:

- a = √2 − cos(2π × cutoff / rate)
- b = √2 − 1
- c = (a − √((a + b)(a − b))) / b
- The factors are 8192c and −4096c², without their fractions.

**In a scrambled file** each scale is combined with a number by an exclusive or, and only 13 bits of the result count. The next number is the last one times a factor plus a step, in 15 bits. Channels share the numbers. The first number, the factor and the step are the key. The game's program has a word and a table that they're worked out from. The port reads both from the player's copy each time it starts, and neither they nor the key are in this repository.

**To repeat**, the original keeps the decoder's last samples and its place in the numbers when it reaches the start of the loop, and goes back to them from its end.

## The table of music

The music of the game is in archives, each with a table that says how to play its files. `cBgmData` loads both, and `game/sound.h` in `chain-yanker` has the functions. The table starts with a header, and its lowest bytes come first.

| Offset | Size | What it is |
|---|---:|---|
| 0x00 | 4 | The number of entries |
| 0x04 | 4 | Where they start. The game adds the table's address to it |
| 0x08 | 4 | Where a second list starts, in the same way |

An entry is 32 bytes. A request for music is the number of an entry.

| Offset | Size | What it is |
|---|---:|---|
| 0x02 | 2 | The file's number in the archive |
| 0x04 | 2 | The frames that it takes to fade in |
| 0x06 | 2 | The frames that it takes to fade out |
| 0x08 | 2 | Samples a second |
| 0x0A | 1 | The number of tracks that play together |
| 0x0B | 1 | 2 bits for which of the game's volumes it goes by, then the number of channels |
| 0x0C | 1 | The volume, up to 127 |
| 0x0D | 1 | A second volume, which the game keeps as a part of the first |
| 0x0F | 1 | How many seconds to read ahead |
| 0x10 | 1 | Not 0 if it's loaded first and played from memory |

The volume is multiplied by the game's own for that kind of music and by the fade. A table in the game's program turns the result into tenths of a decibel. The port reads that table from the player's copy.
