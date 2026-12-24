// The graphics chip (GS), and the way that packets reach it: the DMA controller, VIF1 and the GIF.
//
// Packets are processed when they're sent, so there's never anything to wait for. Only part of the hardware is here:
// images copied to video memory, and sprites. Anything else is logged the first time and left out. That includes
// programs for the second vector unit, which most 3D drawing needs.
//
// The threads of ps2host/os.h may use these. Any others have to take turns.
#ifndef PS2HOST_GRAPHICS_H
#define PS2HOST_GRAPHICS_H

#include <cstddef>

namespace Ps2Host {

// A packet holds the console's addresses, which have 28 bits. A pointer doesn't fit there, so memory that packets are
// in or refer to needs an address first. The start has to be a multiple of 16. Returns false if it isn't, or if there's
// no room. Adding the same memory again does nothing.
bool AddMemory(void* start, std::size_t size);

// The address of something in that memory, or 0 if it's elsewhere.
unsigned int GetAddress(const void* pointer);

// The other way round, or null. The top 4 bits, which choose how the console's processor caches it, don't count.
void* GetPointer(unsigned int address);

// Sends a chain of packets to VIF1, with the tags, as the DMA controller does in source chain mode. The address is the
// first tag's. Returns false, after logging why, if the chain is broken off.
bool SendChain(unsigned int address);

// Writes one of the chip's registers, by its number in a packet.
void WriteRegister(int number, unsigned long long value);

// Shows part of video memory in the window, as a television does. The address is in units of 2048 words and the width
// of the buffer in units of 64 pixels, as in the register FRAME. The buffer has 32 bits a pixel.
void ShowFrame(int address, int bufferWidth, int width, int height);

// Clears video memory and the registers.
void ResetGraphics();

} // namespace Ps2Host

#endif
