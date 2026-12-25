// What draws the shapes that the chip's registers describe, and shows the picture.
#ifndef PS2HOST_GRAPHICS_RENDERER_H
#define PS2HOST_GRAPHICS_RENDERER_H

#include <cmath>
#include <cstdint>
#include <memory>

#include "graphics/memory.h"

#define PIXEL_SHAPE const Shape&

namespace Ps2Host {

using uint = std::uint32_t;
using wide = std::int64_t;
using std::floor;

#include "graphics/pixel.h"

// A shape, and the memory it's drawn with.
struct Drawing {
    Shape shape;
    Buffer frame, depth, texture;
    bool usesDepth;      // reads or writes the depth buffer
    Area used;           // the part of the texture that it can read
    int firstColour;     // the number in the palette of a 4-bit texture's first colour
    const uint* palette; // 256 colours, which may change after the call
    // The opacity of a texture that has none, or one bit for it: if the bit is clear, and if it's set. Black without
    // the bit can be transparent instead.
    uint opacityClear, opacitySet;
    bool hidesBlack;
};

// The 32-bit colour that a pixel of the texture is.
inline uint ReadTexel(const Drawing& drawing, int x, int y) {
    const uint value = ReadPixel(drawing.texture, x, y);
    const int bits = PixelBits(drawing.texture.format);
    if (bits <= 8) {
        return drawing.palette[(value + static_cast<uint>(drawing.firstColour)) & 0xFF];
    }
    if (bits == 32) {
        return value;
    }
    const bool isSet = bits == 16 && (value & 0x8000) != 0;
    const uint opacity = isSet ? drawing.opacitySet : value == 0 && drawing.hidesBlack ? 0 : drawing.opacityClear;
    return (bits == 16 ? Widen(value) : value) | opacity << 24;
}

// The first of the renderer's pixels at or after a place in sixteenths of the console's.
inline int FirstPixel(int place, uint scale) {
    const std::int64_t whole = static_cast<std::int64_t>(place) * scale;
    const std::int64_t part = 16 * SCALE_ONE;
    return static_cast<int>(whole >= 0 ? (whole + part - 1) / part : -(-whole / part));
}

class Renderer {
  public:
    virtual ~Renderer() = default;

    virtual Scale GetScale() const = 0;
    virtual void Draw(const Drawing& drawing) = 0;

    // Video memory is about to be read or written without the renderer. It's up to date after this.
    virtual void BeforeRead(const Buffer& buffer, const Area& area) = 0;
    virtual void BeforeWrite(const Buffer& buffer, const Area& area) = 0;

    // Shows part of a buffer in the window.
    virtual void Show(const Buffer& buffer, const Area& area) = 0;

    // Video memory was cleared.
    virtual void Reset() = 0;
};

// The one that everything goes through. It's the processor's unless another one was chosen.
Renderer& GetRenderer();
void SetRenderer(std::unique_ptr<Renderer> renderer);

std::unique_ptr<Renderer> MakeProcessorRenderer();

// Shows part of a buffer that is up to date in video memory.
void ShowMemory(const Buffer& buffer, const Area& area);

// Brings all of video memory up to date.
void FinishDrawing();

} // namespace Ps2Host

#endif
