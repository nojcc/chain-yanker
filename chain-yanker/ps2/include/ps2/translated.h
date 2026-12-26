/* What the code that scripts/translate.py writes is made of. Its pointers are addresses in the block of memory that
 * ps2host/memory.h makes. */
#ifndef PS2_TRANSLATED_H
#define PS2_TRANSLATED_H

#include "ps2host/memory.h"
#include "ps2host/rounding.h"

#ifdef __cplusplus
#include <type_traits>

extern "C" {
#endif

typedef unsigned int u32;

/* The host's pointer to an address, and the address of something in the block. */
#define PTR(type, address) ((type)(PS2HOST_MEMORY + (u32)(address)))
#define ADDRESS(pointer) ((u32)((unsigned long long)(pointer) - PS2HOST_MEMORY))

/* The function at an address. */
#define CALL(type, address) ((type)Ps2Host_GetFunction(address))

/* How many elements are between two pointers. Like the PS2's compiler, this shifts if the size is a power of 2, which
 * rounds down. */
#define ELEMENTS(bytes, size) ((size) & ((size) - 1) ? (int)(bytes) / (int)(size) : (int)(bytes) >> __builtin_ctz(size))

/* Moves a pointer, and gives what it was before. */
static __inline__ u32 PostAdd(u32* pointer, u32 bytes) {
    const u32 before = *pointer;
    *pointer = before + bytes;
    return before;
}

/* The address of one of a file's own variables or texts, which are together in one structure. */
#define OWN(name) (OWN_AT + (u32) __builtin_offsetof(struct own_, name))

/* The variables of a function that something takes the address of. */
#define ENTER_FRAME(type)                                                                                              \
    const Ps2HostFrame frame_ __attribute__((cleanup(Ps2Host_LeaveFrame))) = Ps2Host_EnterFrame(sizeof(type));         \
    type* const FRAME = PTR(type*, frame_.address)
#define COPY(to, ...) __builtin_memcpy(to, &(__VA_ARGS__), sizeof(__VA_ARGS__))

/* For a parameter that's a char or a short: the function has to cut off what doesn't fit, as the PS2's compiler makes
 * it do. Some systems leave that to the caller, but one that declares the parameter as an int doesn't know. */
#define CUT(parameter) __asm__("" : "+r"(parameter));

/* For a function that works with floats: until it returns, they're rounded as on the PS2. */
#define ENTER_FLOATS                                                                                                   \
    const Ps2HostRounding rounding_ __attribute__((cleanup(Ps2Host_RestoreRounding))) = Ps2Host_UseConsoleRounding();

/* A number that the compiler works out from others. The PS2's rounded it to the nearest one. */
#define CONSTANT(type, ...)                                                                                            \
    (__extension__({                                                                                                   \
        static const type constant_ = (__VA_ARGS__);                                                                   \
        constant_;                                                                                                     \
    }))

/* Math with doubles, for which the PS2 has functions instead of instructions. They round to the nearest number. */
double Ps2_AddDoubles(double a, double b);
double Ps2_SubtractDoubles(double a, double b);
double Ps2_MultiplyDoubles(double a, double b);
double Ps2_DivideDoubles(double a, double b);
float Ps2_DoubleToFloat(double value);

/* a += b and the like, if the result is a double until it's converted and stored. */
#define UPDATE(variable, function, value, convert)                                                                     \
    (__extension__({                                                                                                   \
        const double value_ = (value);                                                                                 \
        __typeof__(variable)* const variable_ = &(variable);                                                           \
        *variable_ = convert(function(*variable_, value_));                                                            \
    }))

/* With AddressSanitizer, nothing may use the bytes from the end of each of those variables to the next one. */
#if defined(__has_feature)
#if __has_feature(address_sanitizer)
void __asan_poison_memory_region(const volatile void*, __SIZE_TYPE__);
#define GUARD(name) char name##_guard[16] __attribute__((aligned(16)));
#define GUARD_ON(name)                                                                                                 \
    __asan_poison_memory_region(&FRAME->name + 1, (char*)(&FRAME->name##_guard + 1) - (char*)(&FRAME->name + 1));
#endif
#endif
#ifndef GUARD
#define GUARD(name)
#define GUARD_ON(name)
#endif

/* What a translated file has: the functions that something can call by their address, and its own variables with their
 * first values. The others start as zeros. */
typedef struct Ps2TranslatedFunction {
    u32 address;
    Ps2HostFunction function;
} Ps2TranslatedFunction;

typedef struct Ps2TranslatedFile {
    const Ps2TranslatedFunction* functions;
    u32 functionCount;
    u32 address;
    u32 size;
    u32 valuesSize;
    const void* values;
} Ps2TranslatedFile;

/* Gives the files' own variables memory with their first values, and puts the functions at their addresses. Returns 0,
 * after logging why, if it can't. */
int Ps2_AddTranslatedFiles(const Ps2TranslatedFile* const* files, int count);

/* The same for all of the program's files. cmake/Translate.cmake writes it. */
int Ps2_AddTranslatedCode(void);

#ifdef __cplusplus
}

/* An address that becomes any pointer of the host. */
struct Ps2Argument {
    u32 address;

    template <typename T> operator T*() const {
        if constexpr (std::is_function_v<T>) {
            return address != 0 ? reinterpret_cast<T*>(Ps2Host_GetFunction(address)) : nullptr;
        } else {
            return static_cast<T*>(Ps2Host::PointerTo(address));
        }
    }
};
#endif

#endif
