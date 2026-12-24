/* Corrects a struct of the decompilation's godhand/tim2.h, and keeps the rest of it. A
 * block of a texture file has a 4-byte address, which isn't a pointer here. */
#ifndef PS2_REPLACEMENTS_TIM2_H
#define PS2_REPLACEMENTS_TIM2_H

#define TexUpBlock TexUpBlockOriginal
#include_next "godhand/tim2.h"
#undef TexUpBlock

typedef struct TexUpBlock {
    int unk0;
    unsigned int data; /* an offset, then the PS2 address that packets use */
    int unk8;
    int unkC;
} TexUpBlock;

#endif
