// What draws the shapes that the chip's registers describe, and shows the picture.
#ifndef PS2HOST_GRAPHICS_RENDERER_H
#define PS2HOST_GRAPHICS_RENDERER_H

#include <cmath>
#include <cstdint>
#include <memory>

#include "graphics/memory.h"

// For what is done for every pixel. The compiler can only leave out the parts that a shape doesn't use, and choose once
// for the whole shape, if there are no calls in between.
#ifdef _MSC_VER
#define PIXEL_CODE __forceinline
#else
#define PIXEL_CODE __attribute__((always_inline)) inline
#endif
#define PIXEL_SHAPE const Shape&

namespace Ps2Host {

using uint = std::uint32_t;
using std::floor;

#include "graphics/pixel.h"

// A part of a buffer, in its pixels. The right and the bottom are the first ones outside.
struct Area {
    int left, top, right, bottom;
};

// A shape, and the memory it's drawn with.
struct Drawing {
    Shape shape;
    Buffer frame, depth, texture;
    bool usesDepth;      // reads or writes the depth buffer
    Area used;           // the part of the texture that it can read
    int firstColour;     // the number in the palette of a 4-bit texture's first colour
    const uint* palette; // 256 colours, which may change after the call
};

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
