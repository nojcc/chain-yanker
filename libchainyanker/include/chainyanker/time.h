// Time as a PS2 program counts it: in vertical blanks, 60000 / 1001 a second as in NTSC.
#ifndef CHAINYANKER_TIME_H
#define CHAINYANKER_TIME_H

namespace ChainYanker {

// Waits for the next vertical blank. Returns how many there were since the last call, which is more than 1 if the
// program was late. After a long pause, the ones it missed are skipped.
int WaitForVerticalBlank();

// With true, WaitForVerticalBlank returns 1 at once, so that a program runs as fast as it can and always the same way.
void SkipWaits(bool skip);

} // namespace ChainYanker

#endif
