/* Corrects the parts of the decompilation's godhand/cIDBase.h that count on 4-byte
 * pointers, and keeps the rest of it. An entry holds pointers, so it's larger here, and
 * so is the drawing state, a cScrSpriteDraw, which starts with two. */
#ifndef PS2_REPLACEMENTS_CIDBASE_H
#define PS2_REPLACEMENTS_CIDBASE_H

#define cIDBaseDraw cIDBaseDrawOriginal
#include_next "godhand/cIDBase.h"
#undef cIDBaseDraw

#undef IDBASE_ENT_SIZE
#define IDBASE_ENT_SIZE ((int)sizeof(cIDBaseEnt))
#undef IDBASE_OFFSET
/* offsetof, without <stddef.h>: some files that use this have their own version of it. */
#define IDBASE_OFFSET(field) ((int)__builtin_offsetof(cIDBaseObj, field))

typedef struct cIDBaseDraw {
    _Alignas(8) char unk00[2 * sizeof(void*) + 0x20]; /* the sprites, the textures and the scales */
    int colorNo;
    int fontNo;
    short unk30; /* the depth */
    char unk32[0xE];
} cIDBaseDraw;

#endif
