# Movies

The game's movies are in Sofdec, a format by CRI: MPEG-2 video and [ADX](sound.md#adx) sound in one file. In `chain-yanker`, `bindings/sofdec.c` takes a file apart, `bindings/adx.c` decodes the sound, and `bindings/movies.cpp` keeps picture and sound together. [libps2host](../libps2host/README.md) decodes the video, with Ittiam's libmpeg2, and plays the samples.

## How the game plays them

`cMovie` can play three movies at once, each on a track of its own. It has two lists of movies, `D_005E7BF0` for Japanese and `D_005E7D10` for the other languages. An entry says which file a movie is in, how large its pictures are, where they go on the screen, how loud it is, and whether Start ends it. The names of the files come from the player's copy.

1. `cMovie_Start` takes a free track. `cMovieTrack_start` makes a player, gets memory from the game's heaps for three pictures and for what draws them, and starts the file.
2. `func_002B4A50` goes on with every track once per frame. If the player has a new picture, it takes it and gives the last one back. Otherwise it draws the last one again.
3. `func_002D45B0` and `func_002D4340` [draw](game-code.md#drawing) a rectangle with the picture, in front of everything else. It covers the screen, so a movie that's wider than the PS2's 512 pixels loses some detail, unless the [resolution](BUILDING.md#drawing) is higher.
4. When a movie is over, was stopped, or can't be played, the track gives back the player and its memory.

Start ends a movie from its 32nd picture on, which is about a second after it starts. The credits at the end of the game can't be ended.

`func_0030DA08` plays the first movie, and the title screen starts when it's over. The credits play when the game ends, and a menu has them and three more. The port has neither the ending nor the menu yet. The program's `--movie` option plays any of them in place of the first one, as loud as in the menu, which is quieter than the first:

| Number | Movie |
|---|---|
| 1 | The first one |
| 2 | The credits for all languages but Japanese |
| 3, 4 and 5 | The menu's other three |
| 6 | The credits for Japanese |

The original also has ways to play a movie that none of these uses, such as one with half as many lines, and the port leaves them out.

## The file

A file is a program stream, the container of MPEG-1 (ISO/IEC 11172-1). It's a row of packets, and each starts with the bytes 0, 0 and 1, then a code. Numbers have their highest byte first.

| Code | What it is |
|---|---|
| 0xBA | The start of a pack, with 8 more bytes: a time and a rate |
| 0xE0 | A piece of the video |
| 0xC0 | A piece of the sound |
| 0xB9 | The end. What comes after it doesn't count |
| 0xBB and up | Anything else: a list of the streams, padding, CRI's own notes, or more streams. The port skips them |

All but 0xBA and 0xB9 have a size in the next 2 bytes, which counts what follows it. In a piece of video or sound, these come before the data:

- up to 16 bytes of 0xFF
- 2 bytes with the size of a buffer, if they start with the bits 01
- 5 bytes with a time if they start with the bits 0010, 10 bytes with two times if they start with 0011, or else one byte: 0x0F

A piece can start and end anywhere in a picture or in a block of sound. The port puts each stream together again, and doesn't use the times: pictures all last equally long, and so do samples.

## The picture

`func_003447A8` gives the game a picture with 32 bits for a pixel. On the PS2 its pixels are in blocks of 16 by 16, as the video chip makes them. In the port they're in rows from the top left on, for a texture. A row is as wide as the pictures that the game asked for, even if the movie's are narrower.

The pixels are in memory that the game provides, with room for as many pictures as it asks for. A picture stays there until the game gives it back.

The video has brightness for each pixel, and colour for each 2 by 2. The port turns them into red, green and blue as ITU-R BT.601 says, with 16 as black and 235 as white. How the PS2's chip rounds isn't documented, so colours can differ from the console's by a little.

## Picture and sound together

The clock starts when the game takes the first picture, and the sound starts with it. The clock goes by vertical blanks, so pictures change as evenly as the game's frames do. A picture is due one vertical blank ahead of its time. If the game is late, it gets the newest picture that's due, and those before it are skipped.

A device plays samples a little faster or slower than the vertical blanks say. So the port also keeps an average of how far the sound is ahead, and moves the clock once that's more than a picture. A difference of more than a quarter of a second is put right at once.

- If none of the sound is played for a second, there's no device. The pictures go on alone.
- A movie is over when the last picture's time has passed and all of the sound was played, whichever comes later.
- While a movie is paused, both stand still. A movie that's paused before it starts still shows its first picture.
- A movie without sound, or with sound that can't be played, plays silently. Sound has to have 48,000 samples a second, and can't be scrambled.
- A file that's damaged or stops too early is over at that point. If it has no picture, or its pictures are larger than the game asked for, the status is 4 (failed). The port logs all of these.

The PS2's library reads and decodes in the background. The port reads and decodes sound in `Forward325F20_3466A8`, which the game calls once a frame, up to 1.4 seconds ahead, and decodes a picture when it's due.
