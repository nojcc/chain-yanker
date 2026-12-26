// What draws the pictures of ps2host/drawing.h: the processor, or a graphics card.
#ifndef PS2HOST_DRAWING_RENDERER_H
#define PS2HOST_DRAWING_RENDERER_H

#include <cstdint>
#include <memory>

#include "ps2host/drawing.h"

namespace Ps2Host::Rendering {

using uint = std::uint32_t;

// How large pictures are, and which shape they have.
struct View {
    int resolution; // pixels for each place
    int aspectWidth, aspectHeight;
};

// The size of a picture in pixels.
struct Size {
    int width, height;
    int side; // how much of the width is on each side of what a television of 4 by 3 shows
    int resolution;
};

struct Shape {
    const Corner* corners;
    int count;
    Style style;
    bool isStrong; // a graphics card can't mix it by itself
};

struct MeshPart {
    int mesh;
    int first, count; // triangles
    const MeshStyle& look;
    bool isStrong;
};

class Renderer {
  public:
    explicit Renderer(const View& view) : view(view) {
    }
    virtual ~Renderer() = default;

    const View view;

    // Textures and meshes have the numbers that they're given. Making one fails with a reason in the log.
    virtual bool MakeTexture(int number, const uint* colours, int width, int height) = 0;
    virtual void FreeTexture(int number) = 0;
    // The bends are null for a mesh that doesn't bend.
    virtual bool MakeMesh(int number, const MeshCorner* corners, const MeshBend* bends, int cornerCount,
                          const uint* numbers, int numberCount) = 0;
    virtual void FreeMesh(int number) = 0;

    virtual void Start(const Size& size, uint colour) = 0;
    virtual void Draw(const Shape& shape) = 0;
    virtual void Draw(const MeshPart& part) = 0;
    virtual void Show() = 0;

    // Reads the picture that was shown last, as colours in rows whose opacity is 0xFF. Returns false if that fails.
    virtual bool Read(uint* colours) = 0;
};

// The one in use, which is the processor's until another one was set. Setting one, or null for that one again, frees
// all textures and meshes.
Renderer& GetRenderer();
void SetRenderer(std::unique_ptr<Renderer> renderer);

std::unique_ptr<Renderer> MakeProcessorRenderer(const View& view);

// The size of a picture with this many places.
Size FindSize(const View& view, int width, int height);

} // namespace Ps2Host::Rendering

#endif
