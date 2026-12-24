/* Included ahead of every source file from the decompilation. */
#ifndef PS2_DECOMP_H
#define PS2_DECOMP_H

/* The decompilation gives each function its own section, to put it at its
 * original address. Other systems name sections differently, and the port
 * doesn't need them, so section("...") in an attribute list becomes nothing. */
#define section(name)

#endif
