// Time as a PS2 program counts it: in vertical blanks.
#ifndef PS2HOST_TIME_H
#define PS2HOST_TIME_H

namespace Ps2Host {

// How a console's video output works, which depends on where it was sold: 60000 / 1001 vertical blanks a second, or 50.
enum VideoMode { kNtsc, kPal };

// It's NTSC until this is called.
void SetVideoMode(VideoMode mode);

// Waits for the next vertical blank. Returns how many there were since the last call, which is more than 1 if the
// program was late. After a long pause, the ones it missed are skipped.
int WaitForVerticalBlank();

// With true, WaitForVerticalBlank returns 1 at once, so that a program runs as fast as it can and always the same way.
void SkipWaits(bool skip);

} // namespace Ps2Host

#endif
