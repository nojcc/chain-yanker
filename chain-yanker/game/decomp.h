/* Included ahead of every file that scripts/decomp_functions.py writes. Some of them call this
 * function without a declaration. That isn't enough for one that takes any number of
 * arguments, because ARM passes those in another way. */
#ifndef GAME_DECOMP_H
#define GAME_DECOMP_H

/* sprintf */
int func_003A6C58(char* buf, const char* fmt, ...);

#endif
