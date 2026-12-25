// VIF1: reads the codes in a chain of packets. They fill the memory of vector unit 1, start its programs, and pass
// packets on to the GIF.
#ifndef PS2HOST_GRAPHICS_VIF_H
#define PS2HOST_GRAPHICS_VIF_H

namespace Ps2Host {

// Takes the next words of a chain. A code and its data can come in parts. Returns why it can't go on, or null.
const char* TakeWords(const unsigned char* data, int count);

// Forgets a code that came in part.
void DropCode();

// Forgets that, and sets everything that codes can change to 0.
void ResetVif();

} // namespace Ps2Host

#endif
