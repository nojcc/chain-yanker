// Draws on the processor, straight into video memory, in the console's own resolution. It's the reference for the
// other renderer.
#include <algorithm>
#include <vector>

#include "graphics/renderer.h"
#include "ps2host/video.h"

namespace Ps2Host {
namespace {

PIXEL_CODE int Wrap(int value, uint sizeLog, bool clamps) {
    const int last = (1 << sizeLog) - 1;
    return clamps ? std::clamp(value, 0, last) : value & last;
}

// Reads a texture from video memory. There's a version for each format.
template <int kFormat> struct Texels {
    Buffer buffer;
    int firstColour;
    const uint* palette;

    PIXEL_CODE uint Read(PIXEL_SHAPE shape, int u, int v) const {
        u = Wrap(u, shape.widthLog, (shape.flags & SHAPE_CLAMP_U) != 0);
        v = Wrap(v, shape.heightLog, (shape.flags & SHAPE_CLAMP_V) != 0);
        const uint value = ReadPixel({buffer.address, buffer.width, kFormat}, u, v);
        return kFormat == kColour32 ? value : palette[(value + static_cast<uint>(firstColour)) & 0xFF];
    }
    PIXEL_CODE float PlaceAcross(PIXEL_SHAPE, float u, bool) const {
        return u;
    }
    PIXEL_CODE float PlaceDown(PIXEL_SHAPE, float v, bool) const {
        return v;
    }
};

// Twice the area of the triangle that two corners and a place make, or less than 0 if they go round the other way.
PIXEL_CODE std::int64_t Area2(const Shape& shape, int from, int to, int x, int y) {
    return static_cast<std::int64_t>(shape.x[to] - shape.x[from]) * (y - shape.y[from]) -
           static_cast<std::int64_t>(shape.y[to] - shape.y[from]) * (x - shape.x[from]);
}

// Triangles that share an edge don't both draw the pixels on it. They belong to the one below or to the right.
PIXEL_CODE int Bias(const Shape& shape, int from, int to) {
    const bool isTop = shape.y[from] == shape.y[to] && shape.x[to] > shape.x[from];
    const bool isLeft = shape.y[to] < shape.y[from];
    return isTop || isLeft ? 0 : -1;
}

// Calls a function for every pixel that the shape covers.
template <bool kIsSprite, typename Function>
PIXEL_CODE void ForEachPixel(const Shape& shape, const Function& function) {
    if (kIsSprite) {
        for (int y = shape.top; y < shape.bottom; y++) {
            for (int x = shape.left; x < shape.right; x++) {
                function(x, y);
            }
        }
        return;
    }
    const int biasA = Bias(shape, 1, 2), biasB = Bias(shape, 2, 0), biasC = Bias(shape, 0, 1);
    for (int y = shape.top; y < shape.bottom; y++) {
        for (int x = shape.left; x < shape.right; x++) {
            if (Area2(shape, 1, 2, x * 16, y * 16) + biasA >= 0 && Area2(shape, 2, 0, x * 16, y * 16) + biasB >= 0 &&
                Area2(shape, 0, 1, x * 16, y * 16) + biasC >= 0) {
                function(x, y);
            }
        }
    }
}

constexpr uint kDepthTest = 3u << 17, kNoDepthTest = 1u << 17;

// Full-screen shapes come here for every pixel, so there's a version for what most of them use: 16-bit depth buffers,
// and neither a test of the opacity nor bits that stay as they are.
template <int kFormat, bool kIsCommon, bool kIsSprite, bool kIsSmooth> void Fill(const Drawing& drawing) {
    Shape shape = drawing.shape;
    // These say again what the parameters mean, so that the compiler can leave out the rest.
    if (kIsSprite) {
        shape.zAcross = shape.zDown = 0;
        shape.flags &= ~SHAPE_PERSPECTIVE;
        shape.flags = kIsSmooth ? shape.flags | SHAPE_SMOOTH_NEAR : shape.flags & ~SHAPE_SMOOTH_NEAR;
    }
    if (kIsCommon) {
        shape.mask = 0;
        shape.test &= ~1u;
    }
    const Texels<kFormat> texels = {drawing.texture, drawing.firstColour, drawing.palette};
    const Buffer frame = {drawing.frame.address, drawing.frame.width, kColour32};
    const Buffer depth = {drawing.depth.address, drawing.depth.width, kIsCommon ? kDepth16S : drawing.depth.format};
    const bool readsDepth = (shape.test & kDepthTest) != kNoDepthTest;
    const bool readsColour =
        (shape.flags & SHAPE_BLENDS) != 0 || shape.mask != 0 || (shape.test & 1) != 0 || readsDepth;
    const bool writesDepth = (shape.flags & SHAPE_KEEPS_DEPTH) == 0;
    const bool readsAny = readsColour || (shape.flags & SHAPE_TEXTURED) != 0;
    ForEachPixel<kIsSprite>(shape, [&](int x, int y) {
        // What the shape can't leave as it is doesn't have to be read.
        const Pixel before = {readsAny ? ReadPixel(frame, x, y) : 0,
                              drawing.usesDepth && (readsDepth || writesDepth) ? ReadPixel(depth, x, y) : 0};
        const Pixel after = DrawPixel(shape, Scale{SCALE_ONE, SCALE_ONE}, texels, x, y, before);
        if (after.colour != before.colour || !readsAny) {
            WritePixel(frame, x, y, after.colour);
        }
        if (writesDepth && after.depth != before.depth) {
            WritePixel(depth, x, y, after.depth);
        }
    });
}

template <int kFormat, bool kIsCommon> void Choose(const Drawing& drawing) {
    if ((drawing.shape.flags & SHAPE_SPRITE) == 0) {
        Fill<kFormat, kIsCommon, false, false>(drawing);
    } else if ((drawing.shape.flags & SHAPE_SMOOTH_NEAR) != 0) {
        Fill<kFormat, kIsCommon, true, true>(drawing);
    } else {
        Fill<kFormat, kIsCommon, true, false>(drawing);
    }
}

template <int kFormat> void Choose(const Drawing& drawing, bool isCommon) {
    isCommon ? Choose<kFormat, true>(drawing) : Choose<kFormat, false>(drawing);
}

class ProcessorRenderer : public Renderer {
  public:
    Scale GetScale() const override {
        return {SCALE_ONE, SCALE_ONE};
    }

    void Draw(const Drawing& drawing) override {
        const bool isCommon =
            drawing.depth.format == kDepth16S && (drawing.shape.test & 1) == 0 && drawing.shape.mask == 0;
        const int format = (drawing.shape.flags & SHAPE_TEXTURED) != 0 ? drawing.texture.format : kColour32;
        if (format == kIndexed8) {
            Choose<kIndexed8>(drawing, isCommon);
        } else if (format == kIndexed4) {
            Choose<kIndexed4>(drawing, isCommon);
        } else {
            Choose<kColour32>(drawing, isCommon);
        }
    }

    void BeforeRead(const Buffer&, const Area&) override {
    }
    void BeforeWrite(const Buffer&, const Area&) override {
    }
    void Reset() override {
    }

    void Show(const Buffer& buffer, const Area& area) override {
        ShowMemory(buffer, area);
    }
};

std::unique_ptr<Renderer> current;

} // namespace

void ShowMemory(const Buffer& buffer, const Area& area) {
    const int width = area.right - area.left, height = area.bottom - area.top;
    std::vector<unsigned char> pixels(static_cast<std::size_t>(width) * static_cast<std::size_t>(height) * 4);
    unsigned char* to = pixels.data();
    for (int y = 0; y < height; y++) {
        for (int x = 0; x < width; x++, to += 4) {
            const uint colour = ReadPixel(buffer, (area.left + x) % 2048, (area.top + y) % 2048);
            to[0] = static_cast<unsigned char>(colour);
            to[1] = static_cast<unsigned char>(colour >> 8);
            to[2] = static_cast<unsigned char>(colour >> 16);
            to[3] = 0xFF;
        }
    }
    ShowScreen(pixels.data(), width, height);
}

std::unique_ptr<Renderer> MakeProcessorRenderer() {
    return std::make_unique<ProcessorRenderer>();
}

Renderer& GetRenderer() {
    if (!current) {
        current = MakeProcessorRenderer();
    }
    return *current;
}

void SetRenderer(std::unique_ptr<Renderer> renderer) {
    // Video memory has everything that the last one drew.
    FinishDrawing();
    current = std::move(renderer);
}

void FinishDrawing() {
    constexpr int kRows = static_cast<int>(kMemorySize / 4 / 64);
    GetRenderer().BeforeRead({0, 1, kColour32}, {0, 0, 64, kRows});
}

} // namespace Ps2Host
