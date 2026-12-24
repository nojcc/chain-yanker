// The graphics chip's 4 MB of video memory. Pixels aren't in rows there. Each format has its own order, so an image
// copied in as one format can be read as another, as many programs do.
#ifndef PS2HOST_GRAPHICS_MEMORY_H
#define PS2HOST_GRAPHICS_MEMORY_H

#include <cstdint>

namespace Ps2Host {

enum PixelFormat {
    kColour32 = 0x00,
    kIndexed8 = 0x13,
    kIndexed4 = 0x14,
    kDepth32 = 0x30,
};

bool IsSupported(int format);

// A buffer in video memory: its address in units of 64 words and its width in units of 64 pixels.
struct Buffer {
    int address;
    int width;
    int format;
};

std::uint32_t ReadPixel(const Buffer& buffer, int x, int y);
void WritePixel(const Buffer& buffer, int x, int y, std::uint32_t value);
void ClearVideoMemory();

} // namespace Ps2Host

#endif
