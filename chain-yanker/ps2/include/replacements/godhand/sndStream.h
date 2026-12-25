/* Replaces the decompilation's godhand/sndStream.h, the start of the block that the sound
 * layer reads by offset. So its pointers have to fit in 4 bytes: the player's handle is a
 * number in the port, and the buffer is a PS2 address, for Ps2_Pointer.
 *
 * docs/pointers.csv has the evidence for the corrected fields. */
#ifndef GODHAND_SNDSTREAM_H
#define GODHAND_SNDSTREAM_H

typedef struct SndStream {
    int handle;
    int buf;
    int size;
    int unk0C;
    int nch;
} SndStream;

#endif
