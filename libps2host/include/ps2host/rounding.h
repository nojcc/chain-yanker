/* How the calling thread rounds the results of its float math.
 *
 * The host rounds to the nearest number. The console's processor cuts off what doesn't fit, and takes a number that is
 * too small for an ordinary exponent as 0. Something that a program adds to in every frame ends up different, so its
 * code needs the console's way. The host's libraries are made for the host's.
 *
 * Each thread has its own setting, and starts with the host's. A compiler doesn't expect it to change: it can work math
 * out while it builds the program, or move it from one side of a change to the other. With -frounding-math, Clang and
 * GCC do neither.
 *
 * This doesn't change what is too large: the console has no infinities, and the host does.
 *
 * This header can be used from C too. */
#ifndef PS2HOST_ROUNDING_H
#define PS2HOST_ROUNDING_H

#ifdef __cplusplus
extern "C" {
#endif

/* The setting, as the host's processor has it. */
typedef unsigned long long Ps2HostRounding;

/* These change the setting, and return what it was before. If it's the same already, that takes almost no time. */
Ps2HostRounding Ps2Host_UseConsoleRounding(void);
Ps2HostRounding Ps2Host_UseHostRounding(void);

/* Goes back to what one of them returned. */
void Ps2Host_RestoreRounding(const Ps2HostRounding* before);

#ifdef __cplusplus
}

namespace Ps2Host {

// The console's rounding, for as long as this is in scope.
class ConsoleRounding {
  public:
    ConsoleRounding() : before(Ps2Host_UseConsoleRounding()) {
    }
    ~ConsoleRounding() {
        Ps2Host_RestoreRounding(&before);
    }
    ConsoleRounding(const ConsoleRounding&) = delete;
    ConsoleRounding& operator=(const ConsoleRounding&) = delete;

  private:
    const Ps2HostRounding before;
};

// The host's rounding, for as long as this is in scope.
class HostRounding {
  public:
    HostRounding() : before(Ps2Host_UseHostRounding()) {
    }
    ~HostRounding() {
        Ps2Host_RestoreRounding(&before);
    }
    HostRounding(const HostRounding&) = delete;
    HostRounding& operator=(const HostRounding&) = delete;

  private:
    const Ps2HostRounding before;
};

} // namespace Ps2Host
#endif

#endif
