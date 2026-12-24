/* Corrects two macros in the decompilation's godhand/PadRec.h, which put an address
 * in an int to get a field's offset, and keeps the rest of it. */
#ifndef PS2_REPLACEMENTS_PADREC_H
#define PS2_REPLACEMENTS_PADREC_H

#include <stddef.h>

#include_next "godhand/PadRec.h"

#undef PADREC_OFFSET
#define PADREC_OFFSET(field) offsetof(PadRec, field)
#undef PADSAMPLE_OFFSET
#define PADSAMPLE_OFFSET(field) offsetof(PadSample, field)

#endif
