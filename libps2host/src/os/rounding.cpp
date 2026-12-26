#include "ps2host/rounding.h"

#if defined(__aarch64__)

// The register FPCR
static constexpr Ps2HostRounding kTowardZero = 3 << 22, kNoSmallNumbers = 1 << 24;

static Ps2HostRounding Read() {
    Ps2HostRounding value;
    __asm__ volatile("mrs %0, fpcr" : "=r"(value));
    return value;
}

static void Write(Ps2HostRounding value) {
    __asm__ volatile("msr fpcr, %0" : : "r"(value) : "memory");
}

#elif defined(__x86_64__) || defined(_M_X64)

#include <xmmintrin.h>

// The register MXCSR, which has one bit for small results and one for small operands
static constexpr Ps2HostRounding kTowardZero = 3 << 13, kNoSmallNumbers = 1 << 15 | 1 << 6;

static Ps2HostRounding Read() {
    return _mm_getcsr();
}

static void Write(Ps2HostRounding value) {
    _mm_setcsr(static_cast<unsigned int>(value));
}

#else
#error "Nothing here says how this processor changes its rounding."
#endif

// Writing takes much longer than reading.
static Ps2HostRounding Change(Ps2HostRounding clear, Ps2HostRounding set) {
    const Ps2HostRounding before = Read(), after = (before & ~clear) | set;
    if (after != before) {
        Write(after);
    }
    return before;
}

Ps2HostRounding Ps2Host_UseConsoleRounding(void) {
    return Change(0, kTowardZero | kNoSmallNumbers);
}

Ps2HostRounding Ps2Host_UseHostRounding(void) {
    return Change(kTowardZero | kNoSmallNumbers, 0);
}

void Ps2Host_RestoreRounding(const Ps2HostRounding* before) {
    if (Read() != *before) {
        Write(*before);
    }
}
