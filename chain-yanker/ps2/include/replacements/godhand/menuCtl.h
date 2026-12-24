/* Corrects a declaration in the decompilation's godhand/menuCtl.h and keeps the
 * rest of it. The include path puts this folder first, so game code that
 * includes "godhand/menuCtl.h" gets this file, which then includes the original.
 *
 * docs/pointers.csv has the evidence for the correction. */
#ifndef PS2_REPLACEMENTS_MENUCTL_H
#define PS2_REPLACEMENTS_MENUCTL_H

/* The original's declaration goes to a name that nothing uses. */
#define func_00323918 decomp_func_00323918
#include_next "godhand/menuCtl.h"
#undef func_00323918

#ifdef __cplusplus
extern "C" {
#endif

/* Opens a file. The result is its handle, which the original declares as int. */
extern void* func_00323918(int a0, int idx);

#ifdef __cplusplus
}
#endif

#endif
