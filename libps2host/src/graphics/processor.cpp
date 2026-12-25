// Draws on the processor, straight into video memory, in the console's own resolution. It's the reference for the
// other renderer.
#include <algorithm>
#include <bitset>
#include <vector>

#include "graphics/renderer.h"
#include "ps2host/video.h"

namespace Ps2Host {
namespace {

// Stands for a texture that was turned into rows of 32-bit colours first.
constexpr int kRows = -1;

// Reads a texture. There's a version for each of the usual formats, which goes to video memory for every pixel. It has
// copies of everything it needs, because the compiler can't tell that writing to video memory leaves the rest as it is.
template <int kFormat> struct Texels {
    Buffer buffer;
    uint firstColour;
    const uint* palette;
    const uint* rows;
    Area used;

    PIXEL_CODE uint Read(PIXEL_SHAPE shape, int u, int v) const {
        u = Wrap(u, shape.wrapU[0], shape.wrapU[1], (shape.flags & SHAPE_CLAMP_U) != 0);
        v = Wrap(v, shape.wrapV[0], shape.wrapV[1], (shape.flags & SHAPE_CLAMP_V) != 0);
        if (kFormat == kRows) {
            u = std::clamp(u, used.left, used.right - 1) - used.left;
            v = std::clamp(v, used.top, used.bottom - 1) - used.top;
            return rows[v * (used.right - used.left) + u];
        }
        const uint value = ReadPixel({buffer.address, buffer.width, kFormat}, u, v);
        return kFormat == kColour32 ? value : palette[(value + firstColour) & 0xFF];
    }
    PIXEL_CODE float PlaceAcross(PIXEL_SHAPE, float u, bool) const {
        return u;
    }
    PIXEL_CODE float PlaceDown(PIXEL_SHAPE, float v, bool) const {
        return v;
    }
};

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
    for (int y = shape.top; y < shape.bottom; y++) {
        for (int x = shape.left; x < shape.right; x++) {
            if (IsInside(shape, {SCALE_ONE, SCALE_ONE}, x, y)) {
                function(x, y);
            }
        }
    }
}

constexpr uint kDepthTest = 3u << 17, kNoDepthTest = 1u << 17;

// Full-screen shapes come here for every pixel, so there's a version for what most of them use: 32-bit pictures, 16-bit
// depth buffers, one colour, and nothing of what is in these lists.
constexpr uint kRareTests = 1u | 1u << 14; // of the new opacity, and of the one in the picture
constexpr uint kRareFlags = SHAPE_SHADED | SHAPE_FOGGED | SHAPE_OPAQUE | SHAPE_COLOUR_16 | SHAPE_COLOUR_24;

bool IsCommon(const Drawing& drawing) {
    const Shape& shape = drawing.shape;
    return drawing.frame.format == kColour32 && drawing.depth.format == kDepth16S && (shape.test & kRareTests) == 0 &&
           (shape.flags & kRareFlags) == 0 && shape.mask == 0;
}

template <int kFormat, bool kIsCommon, bool kIsSprite, bool kIsSmooth>
void Fill(const Drawing& drawing, const uint* rows) {
    Shape shape = drawing.shape;
    // These say again what the parameters mean, so that the compiler can leave out the rest.
    if (kIsSprite) {
        shape.zAcross = shape.zDown = 0;
        shape.flags &= ~SHAPE_PERSPECTIVE;
        shape.flags = kIsSmooth ? shape.flags | SHAPE_SMOOTH_NEAR : shape.flags & ~SHAPE_SMOOTH_NEAR;
    }
    if (kIsCommon) {
        shape.mask = 0;
        shape.mostDepth = 0xFFFF;
        shape.test &= ~kRareTests;
        shape.flags &= ~kRareFlags;
    }
    const Texels<kFormat> texels = {drawing.texture, static_cast<uint>(drawing.firstColour), drawing.palette, rows,
                                    drawing.used};
    const Buffer frame = {drawing.frame.address, drawing.frame.width, kIsCommon ? kColour32 : drawing.frame.format};
    const Buffer depth = {drawing.depth.address, drawing.depth.width, kIsCommon ? kDepth16S : drawing.depth.format};
    const bool readsDepth = (shape.test & kDepthTest) != kNoDepthTest;
    const bool readsColour =
        (shape.flags & SHAPE_BLENDS) != 0 || shape.mask != 0 || (shape.test & kRareTests) != 0 || readsDepth;
    const bool writesDepth = (shape.flags & SHAPE_KEEPS_DEPTH) == 0;
    const bool readsAny = readsColour || (shape.flags & SHAPE_TEXTURED) != 0;
    ForEachPixel<kIsSprite>(shape, [&](int x, int y) {
        // What the shape can't leave as it is doesn't have to be read.
        const Pixel before = {readsAny ? ReadColour(frame, x, y) : 0,
                              drawing.usesDepth && (readsDepth || writesDepth) ? ReadPixel(depth, x, y) : 0};
        const Pixel after = DrawPixel(shape, Scale{SCALE_ONE, SCALE_ONE}, texels, x, y, before);
        if (after.colour != before.colour || !readsAny) {
            WriteColour(frame, x, y, after.colour);
        }
        if (writesDepth && after.depth != before.depth) {
            WritePixel(depth, x, y, after.depth);
        }
    });
}

template <int kFormat, bool kIsCommon> void Choose(const Drawing& drawing, const uint* rows) {
    if ((drawing.shape.flags & SHAPE_SPRITE) == 0) {
        Fill<kFormat, kIsCommon, false, false>(drawing, rows);
    } else if ((drawing.shape.flags & SHAPE_SMOOTH_NEAR) != 0) {
        Fill<kFormat, kIsCommon, true, true>(drawing, rows);
    } else {
        Fill<kFormat, kIsCommon, true, false>(drawing, rows);
    }
}

template <int kFormat> void Choose(const Drawing& drawing, const uint* rows = nullptr) {
    IsCommon(drawing) ? Choose<kFormat, true>(drawing, rows) : Choose<kFormat, false>(drawing, rows);
}

// Whether a shape can change the memory that its texture is in.
bool ReadsItself(const Drawing& drawing) {
    const Shape& shape = drawing.shape;
    std::bitset<kPages> drawn;
    const auto mark = [&](int page, int, int) { drawn.set(static_cast<std::size_t>(page)); };
    const Area area = {shape.left, shape.top, shape.right, shape.bottom};
    ForEachPage(drawing.frame, area, mark);
    if (drawing.usesDepth && (shape.flags & SHAPE_KEEPS_DEPTH) == 0) {
        ForEachPage(drawing.depth, area, mark);
    }
    bool isShared = false;
    ForEachPage(drawing.texture, drawing.used,
                [&](int page, int, int) { isShared = isShared || drawn.test(static_cast<std::size_t>(page)); });
    return isShared;
}

class ProcessorRenderer : public Renderer {
  public:
    Scale GetScale() const override {
        return {SCALE_ONE, SCALE_ONE};
    }

    void Draw(const Drawing& drawing) override {
        const bool isTextured = (drawing.shape.flags & SHAPE_TEXTURED) != 0;
        const int format = isTextured ? drawing.texture.format : kColour32;
        // The chip reads a part of its memory ahead, so a shape that draws over its own texture gets it as it was.
        // Programs draw in strips that are as wide as that part, to be sure of it.
        const bool isUsual = format == kColour32 || format == kIndexed8 || format == kIndexed4;
        if (!isUsual || (isTextured && ReadsItself(drawing))) {
            const Area& used = drawing.used;
            rows.clear();
            for (int y = used.top; y < used.bottom; y++) {
                for (int x = used.left; x < used.right; x++) {
                    rows.push_back(ReadTexel(drawing, x, y));
                }
            }
            Choose<kRows>(drawing, rows.data());
        } else if (format == kIndexed8) {
            Choose<kIndexed8>(drawing);
        } else if (format == kIndexed4) {
            Choose<kIndexed4>(drawing);
        } else {
            Choose<kColour32>(drawing);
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

  private:
    std::vector<uint> rows; // of the last texture that was copied
};

std::unique_ptr<Renderer> current;

} // namespace

void ShowMemory(const Buffer& buffer, const Area& area) {
    const int width = area.right - area.left, height = area.bottom - area.top;
    std::vector<unsigned char> pixels(static_cast<std::size_t>(width) * static_cast<std::size_t>(height) * 4);
    unsigned char* to = pixels.data();
    for (int y = 0; y < height; y++) {
        for (int x = 0; x < width; x++, to += 4) {
            const uint colour = ReadColour(buffer, (area.left + x) % 2048, (area.top + y) % 2048);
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
