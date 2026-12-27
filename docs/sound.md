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

## Banks of effects

Sound effects are in banks, one in each file. Two are always loaded, and each room has one of its own. `cSeData` loads them, and [the sound driver](#the-sound-driver) plays them. Numbers have their lowest byte first, and a place in the file is counted from its start.

| Offset | Size | What it is |
|---|---:|---|
| 0x00 | 4 | What marks the format, which the port reads from the game's program |
| 0x04 | 4 | The version, a float: 1.1 |
| 0x08 | 4 | The bank's number |
| 0x0C | 1 | 0. The game sets it once it has added the file's address to the places |
| 0x10 | 4 | Where the list of effects is |
| 0x18 | 4 | Where the list for CRI's library is, or 0 |
| 0x20, 0x24 | 4 each | Where the table of samples is, and its size |
| 0x28, 0x2C | 4 each | Where the samples are, and their size |
| 0x30 | 4 | Where the name of an archive for CRI's library is, or 0 |

On the PS2 the table of samples goes to the I/O processor's memory and the samples to the sound processor's, and the game then keeps only what comes before them. In the port the [sound driver](#the-sound-driver) takes both at once. When the game hands it the bank, it decodes the samples and keeps only those. The archive isn't loaded.

**The list** starts with how many effects there are, then at 0x04 where they start, at 0x10 where the table of curves is, and at 0x14 how many choices of curves that has. An effect is 48 bytes:

| Offset | Size | What it is |
|---|---:|---|
| 0x04 | 2 | The sample's number |
| 0x06 | 1 | The first voice it may use |
| 0x07 | 1 | How many more after that |
| 0x08 | 1 | The priority |
| 0x09 | 1 | How it follows a place in the world |
| 0x0E | 2 | Flags. 1, 2 and 4 keep the distance or the direction from changing the volume, the pitch and the pan. 0x20 lets it end one of the same priority. 0x8000 means there's no effect |
| 0x10, 0x12 | 2 each | The volume in stereo, and in surround sound |
| 0x14, 0x16 | 2 each | The pan in stereo, and in surround sound |
| 0x18, 0x1A | 2 each | The lowest and the highest random pitch |
| 0x1C | 2 | The pitch, which is added to that |
| 0x1E | 1 | The choice of curves |
| 0x20 | 1 | Flags. 0x80 marks one that another effect can stop |
| 0x21 | 1 | How many effects after this one can be played in its place, at random |
| 0x22 | 1 | How many frames have to pass before it's played again |
| 0x23 | 1 | How many others have to be played before one of those is again |
| 0x24, 0x25, 0x26 | 1 each | More flags for a place in the world and for slow motion |
| 0x28 | 2 | The number of a file for CRI's library, or 0xFFFF |

**The table of samples** has 16 bytes for each: where it is among the samples, its rate, and the two words of its envelope, which are those of the sound processor.

**The samples** are in the format of the sound processor. A block is 16 bytes: a byte with a shift and the choice of a filter, a byte with flags, and 28 samples of 4 bits. A flag of 1 ends the sound, 2 makes it repeat, and 4 marks where it goes back to. `libps2host` decodes each sound once, however many entries of the table share it.

**The sound processor's memory** is 2 MB. The game keeps the first half for the two banks that are always loaded, and the second for the room's and its enemies'. The port doesn't have that memory. The game still chooses an address in it for each bank, and the driver only uses that to know which samples belong to a bank.

## The sound driver

Sound effects go through Capcom's sound driver (`Sde*`). On the PS2 one half runs on the main processor and the other on the I/O processor, which is next to the sound processor. The port builds the first half from the decompilation, as far as that has it, and `bindings/sound_driver.cpp` replaces the second. The decompilation has no C yet for what finds a voice for an effect and how loud it is at a distance. That gives [libps2host](../libps2host/README.md#sound) the sound that each voice plays, its rate, its envelope and how loud it is on each side.

**A request** starts, stops or changes a sound. Each frame the first half follows the requests that wait:

- An effect names a first voice, how many voices after it it may use, and a priority. It takes a free voice, or else ends the oldest of those with the lowest priority. If that priority is higher than its own, it isn't played. If it's the same, it's only played if the effect says so.
- These voices are only places in a table. Each is tied to a voice of the sound processor: there are 24 for the effects that name one of the first 24, and 24 for the others.
- A sound stops at once, as its envelope says, or after a fade over a number of frames.

**An order** goes to the second half for each of the 48 voices, once a frame. It has the sound's number, the bank and the sample, a pitch, how loud each side is, and whether to start, stop or cut off. The answer says whether the voice has started and ended. It's read a frame later, and an ended sound frees its places in both tables.

**How loud** a side is comes from the effect's volume, up to 127, the fade, the game's volumes, and in stereo a pan from 0 (left) over 64 to 127. In mono both sides are the same. In surround sound a table in the game's program has both sides for each degree, and the port reads it from the player's copy.

**The pitch** is in steps of 1/128 of a semitone from the sample's own rate. An effect can have a range, for a random pitch each time.

The port leaves out what else the driver does: sequences, sounds that are streamed from the disc, reverb, and effects in a bank's second part, which CRI's library plays. A request for one of those ends at once.
