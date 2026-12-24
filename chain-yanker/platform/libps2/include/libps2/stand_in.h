/* What every stand-in for a PS2 library function shares. */
#ifndef LIBPS2_STAND_IN_H
#define LIBPS2_STAND_IN_H

#ifdef __cplusplus
#define PS2_BEGIN_DECLS extern "C" {
#define PS2_END_DECLS }
#else
#define PS2_BEGIN_DECLS
#define PS2_END_DECLS
#endif

/* Marks a function that no header in the decompilation declares, so its
 * parameters and return type may be wrong. scripts/stand_ins.py reads it. */
#define PS2_UNCONFIRMED

/* Logs the function's name the first time it's called. */
#define STAND_IN(name)                                                                                                 \
    do {                                                                                                               \
        static int called;                                                                                             \
        Ps2_LogFirstCall(&called, #name);                                                                              \
    } while (0)

PS2_BEGIN_DECLS

void Ps2_LogFirstCall(int* called, const char* name);

PS2_END_DECLS

#endif
