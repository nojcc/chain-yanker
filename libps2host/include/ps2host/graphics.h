// The graphics chip (GS), and the way that packets reach it: the DMA controller, VIF1 and the GIF.
//
// Packets are processed when they're sent, so there's never anything to wait for. That includes the programs of vector
// unit 1, which make the packets for most 3D drawing. Only part of the hardware is here, which the README lists.
// Anything else is logged the first time and left out.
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

// Where the DMA controller sends packets, by the number of its channel. VIF1 also reads the second half of each tag.
enum Channel { kVif1 = 1, kGif = 2 };

// Sends a chain of packets, as the DMA controller does in source chain mode. The address is the first tag's. Returns
// false, after logging why, if the chain is broken off.
bool SendChain(Channel channel, unsigned int address);

// Sends one packet to the GIF, of this many times 16 bytes. It can be anywhere in memory.
void SendPacket(const void* packet, int size);

// Writes one of the chip's registers, by its number in a packet.
void WriteRegister(int number, unsigned long long value);

// Takes the next bytes of an image that the registers say to copy out of video memory. The console's DMA controller
// gets them from the chip. After the end of the image, the rest stays as it is.
void ReadImage(void* to, std::size_t size);

// The registers that choose what the television shows, by the last two digits of their addresses.
enum DisplayRegister {
    kPmode = 0x00,
    kSmode2 = 0x20,
    kDispFb1 = 0x70,
    kDisplay1 = 0x80,
    kDispFb2 = 0x90,
    kDisplay2 = 0xA0,
    kBgColour = 0xE0,
};
void WriteDisplayRegister(int number, unsigned long long value);

// Shows in the window what those registers choose. A television does that at every vertical blank, so a program calls
// this after one. The picture fills the window, wherever the registers place it on the television.
void ShowDisplay();

// Clears video memory and the registers, so that nothing is shown.
void ResetGraphics();

} // namespace Ps2Host

#endif
