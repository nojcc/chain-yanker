/* What the bindings for the PS2 library functions share. */
#ifndef BINDINGS_STAND_IN_H
#define BINDINGS_STAND_IN_H

#include <stdint.h>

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

/* Marks a function that does nothing yet, and records the call. The arguments are
 * the function's own, each in ARG. */
#define STAND_IN(name, ...)                                                                                            \
    do {                                                                                                               \
        const unsigned long long arguments[] = {0, __VA_ARGS__};                                                       \
        Ps2_RecordCall(#name, &arguments[1], (int)(sizeof(arguments) / sizeof(arguments[0])) - 1);                     \
    } while (0)
#define ARG(value) (unsigned long long)(uintptr_t)(value)

PS2_BEGIN_DECLS

void Ps2_RecordCall(const char* name, const unsigned long long* arguments, int count);

PS2_END_DECLS

#endif
