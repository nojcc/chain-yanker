// The graphics chip: its registers, and what writing to them does.
#ifndef PS2HOST_GRAPHICS_CHIP_H
#define PS2HOST_GRAPHICS_CHIP_H

#include <cstdint>

namespace Ps2Host {

// The registers with a use here, by their numbers in a packet. The ones for the second drawing context are 1 higher
// than the first one's.
enum Register {
    kPrim = 0x00,
    kRgbaq = 0x01,
    kSt = 0x02,
    kUv = 0x03,
    kXyzf2 = 0x04,
    kXyz2 = 0x05,
    kTex0 = 0x06,
    kClamp = 0x08,
    kFog = 0x0A,
    kXyzf3 = 0x0C,
    kXyz3 = 0x0D,
    kTex1 = 0x14,
    kXyOffset = 0x18,
    kPrModeCont = 0x1A,
    kPrMode = 0x1B,
    kTexa = 0x3B,
    kFogCol = 0x3D,
    kScissor = 0x40,
    kAlpha = 0x42,
    kColClamp = 0x46,
    kTest = 0x47,
    kPabe = 0x49,
    kFba = 0x4A,
    kFrame = 0x4C,
    kZbuf = 0x4E,
    kBitBltBuf = 0x50,
    kTrxPos = 0x51,
    kTrxReg = 0x52,
    kTrxDir = 0x53,
    kHwReg = 0x54,
};

// Takes 64 bits of an image being copied to video memory.
void WriteImage(std::uint64_t data);

// Logs that something isn't supported, the first time it comes up.
void LogUnsupported(const char* what);

// Sets the display registers to 0, which shows nothing.
void ResetDisplay();

// Forgets packets that were sent in part.
void ResetPackets();

// Takes 16 bytes of the packets that VIF1 passes on.
void WriteDirectPacket(const std::uint64_t (&data)[2]);

// Takes a whole packet from the memory of vector unit 1.
void SendVectorPacket(int address);

} // namespace Ps2Host

#endif
