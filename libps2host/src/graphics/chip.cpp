#include "graphics/chip.h"

#include <algorithm>
#include <cmath>
#include <cstring>
#include <set>
#include <string>
#include <type_traits>
#include <utility>

#include <SDL3/SDL.h>

#include "graphics/memory.h"
#include "ps2host/graphics.h"

// For what is done for every pixel. The compiler can only leave out the parts that a shape doesn't use, and choose once
// for the whole shape, if there are no calls in between.
#ifdef _MSC_VER
#define EVERY_PIXEL __forceinline
#else
#define EVERY_PIXEL __attribute__((always_inline)) inline
#endif

namespace Ps2Host {
namespace {

constexpr int kRegisters = 0x80;

// The shapes that PRIM can choose.
enum Shape { kPoint, kLine, kLineStrip, kTriangle, kTriangleStrip, kTriangleFan, kSprite };

std::uint64_t registers[kRegisters];

struct Vertex {
    int x, y; // in sixteenths of a pixel
    std::uint32_t z;
    float s, t, q;
    int u, v; // in sixteenths of a pixel of the texture
};
Vertex vertices[3];
int vertexCount;

// The palette that the last write to TEX0 loaded.
std::uint32_t palette[256];

// The image being copied to video memory.
Buffer target;
int imageX, imageY, imageWidth, imageHeight;
int imagePosition; // pixels so far

std::uint32_t Bits(std::uint64_t value, int first, int count) {
    return static_cast<std::uint32_t>(value >> first & ((1ull << count) - 1));
}

int Field(std::uint64_t value, int first, int count) {
    return static_cast<int>(Bits(value, first, count));
}

float AsFloat(std::uint32_t bits) {
    float value;
    std::memcpy(&value, &bits, sizeof(value));
    return value;
}

// Entry i of a palette of 256 is in a 16 by 16 image that has bits 3 and 4 of the number trading places.
void LoadPalette(std::uint64_t tex0) {
    const int format = Field(tex0, 20, 6);
    if ((format != kIndexed8 && format != kIndexed4) || Bits(tex0, 61, 3) == 0) {
        return;
    }
    if (Field(tex0, 51, 4) != kColour32 || Bits(tex0, 55, 1) != 0) {
        LogUnsupported("a palette that isn't 32-bit or is in one row");
        return;
    }
    const Buffer buffer = {Field(tex0, 37, 14), 1, kColour32};
    const int first = Field(tex0, 56, 5) * 16;
    const int count = format == kIndexed8 ? 256 : 16;
    for (int i = 0; i < count; i++) {
        const int x = (i & 7) | (i >> 1 & 8);
        const int y = (i >> 3 & 1) | (i >> 4 & 14);
        palette[(first + i) & 0xFF] = ReadPixel(buffer, x, y);
    }
}

int Wrap(int value, int size, int mode) {
    return mode == 0 ? value & (size - 1) : std::clamp(value, 0, size - 1);
}

// The coordinates are whole pixels of the texture.
EVERY_PIXEL std::uint32_t ReadTexel(std::uint64_t tex0, std::uint64_t clamp, int u, int v) {
    const Buffer buffer = {Field(tex0, 0, 14), Field(tex0, 14, 6), Field(tex0, 20, 6)};
    u = Wrap(u, 1 << std::min(Field(tex0, 26, 4), 10), Field(clamp, 0, 2));
    v = Wrap(v, 1 << std::min(Field(tex0, 30, 4), 10), Field(clamp, 2, 2));
    const std::uint32_t value = ReadPixel(buffer, u, v);
    if (buffer.format == kColour32) {
        return value;
    }
    return palette[buffer.format == kIndexed8 ? value : (value + Bits(tex0, 56, 5) * 16) & 0xFF];
}

// The coordinates are in sixteenths of a pixel. A smooth texture mixes the four pixels whose middles are nearest.
EVERY_PIXEL std::uint32_t ReadTexture(std::uint64_t tex0, std::uint64_t clamp, int u, int v, bool isSmooth) {
    if (!isSmooth) {
        return ReadTexel(tex0, clamp, u >> 4, v >> 4);
    }
    u -= 8;
    v -= 8;
    const std::uint32_t right = static_cast<std::uint32_t>(u & 15), below = static_cast<std::uint32_t>(v & 15);
    const std::uint32_t texels[4] = {
        ReadTexel(tex0, clamp, u >> 4, v >> 4), ReadTexel(tex0, clamp, (u >> 4) + 1, v >> 4),
        ReadTexel(tex0, clamp, u >> 4, (v >> 4) + 1), ReadTexel(tex0, clamp, (u >> 4) + 1, (v >> 4) + 1)};
    std::uint32_t result = 0;
    for (int shift = 0; shift < 32; shift += 8) {
        const std::uint32_t upper = (texels[0] >> shift & 0xFF) * (16 - right) + (texels[1] >> shift & 0xFF) * right;
        const std::uint32_t lower = (texels[2] >> shift & 0xFF) * (16 - right) + (texels[3] >> shift & 0xFF) * right;
        result |= (upper * (16 - below) + lower * below) >> 8 << shift;
    }
    return result;
}

// 0x80 times a colour leaves it as it is.
EVERY_PIXEL std::uint32_t Modulate(std::uint32_t texture, std::uint32_t colour) {
    std::uint32_t result = 0;
    for (int shift = 0; shift < 32; shift += 8) {
        result |= std::min((texture >> shift & 0xFF) * (colour >> shift & 0xFF) >> 7, 0xFFu) << shift;
    }
    return result;
}

bool PassesAlphaTest(std::uint64_t test, std::uint32_t alpha) {
    const std::uint32_t reference = Bits(test, 4, 8);
    switch (Bits(test, 1, 3)) {
    case 0:
        return false;
    case 1:
        return true;
    case 2:
        return alpha < reference;
    case 3:
        return alpha <= reference;
    case 4:
        return alpha == reference;
    case 5:
        return alpha >= reference;
    case 6:
        return alpha > reference;
    default:
        return alpha != reference;
    }
}

int Channel(std::uint32_t colour, int shift) {
    return static_cast<int>(colour >> shift & 0xFF);
}

// Mixes a colour with the one in the picture: (A - B) * C / 0x80 + D. ALPHA says what each of them is. A and B can be
// the new colour, the old one or 0, and so can D. C is the opacity of either colour, or a number in the register. The
// opacity itself isn't mixed.
EVERY_PIXEL std::uint32_t Blend(std::uint64_t alpha, bool clamps, std::uint32_t colour, std::uint32_t before) {
    const auto choose = [&](int first) {
        const std::uint32_t which = Bits(alpha, first, 2);
        return which == 0 ? colour : which == 1 ? before : 0;
    };
    const std::uint32_t a = choose(0), b = choose(2), d = choose(6);
    const std::uint32_t choice = Bits(alpha, 4, 2);
    const int c = choice == 0 ? Channel(colour, 24) : choice == 1 ? Channel(before, 24) : Field(alpha, 32, 8);
    std::uint32_t result = colour & 0xFF000000;
    for (int shift = 0; shift < 24; shift += 8) {
        const int value = ((Channel(a, shift) - Channel(b, shift)) * c >> 7) + Channel(d, shift);
        result |= static_cast<std::uint32_t>(clamps ? std::clamp(value, 0, 0xFF) : value & 0xFF) << shift;
    }
    return result;
}

// The registers that a shape is drawn with.
struct Drawing {
    std::uint64_t tex0, clamp, test, colour, alpha;
    bool isTextured, usesPixels;
    bool isSmoothNear, isSmoothFar; // whether to smooth a texture that looks larger than it is, or smaller
    double nearFrom;                // the lowest Q at which it counts as larger
    Buffer frame, depth;
    std::uint32_t mask; // bits of the picture that stay as they are
    bool keepsDepth;
    bool blends, blendsOnlyMarked, clampsColours;
    bool isCommon;                // see DrawPixel
    int left, top, right, bottom; // the area to draw in
    int offsetX, offsetY;         // in sixteenths of a pixel
};

// Full-screen shapes come here for every pixel, so there's a version for what they use: 32-bit textures, 16-bit depth
// buffers, and neither a test of the opacity nor bits that stay as they are.
template <bool kIsCommon>
EVERY_PIXEL void DrawPixel(const Drawing& drawing, int x, int y, std::uint32_t z, int u, int v, bool isSmooth) {
    std::uint32_t colour = Bits(drawing.colour, 0, 32);
    if (drawing.isTextured) {
        const std::uint64_t tex0 = kIsCommon ? drawing.tex0 & ~(0x3Full << 20) : drawing.tex0;
        const std::uint32_t texture = ReadTexture(tex0, drawing.clamp, u, v, isSmooth);
        const std::uint32_t vertexAlpha = colour & 0xFF000000;
        const bool isDecal = Bits(drawing.tex0, 35, 2) == 1;
        colour = isDecal ? texture : Modulate(texture, colour);
        if (Bits(drawing.tex0, 34, 1) == 0) {
            colour = (colour & 0xFFFFFF) | vertexAlpha;
        }
    }

    const Buffer frame = {drawing.frame.address, drawing.frame.width, kColour32};
    const Buffer depth = {drawing.depth.address, drawing.depth.width, kIsCommon ? kDepth16S : drawing.depth.format};
    std::uint32_t mask = kIsCommon ? 0 : drawing.mask;
    bool writesColour = true;
    bool writesDepth = !drawing.keepsDepth;
    if (!kIsCommon && Bits(drawing.test, 0, 1) != 0 && !PassesAlphaTest(drawing.test, colour >> 24)) {
        const std::uint32_t failure = Bits(drawing.test, 12, 2);
        writesColour = failure == 1 || failure == 3;
        writesDepth = writesDepth && failure == 2;
        mask |= failure == 3 ? 0xFF000000 : 0;
    }
    if (depth.format == kDepth16S) {
        z = std::min(z, 0xFFFFu);
    }
    const std::uint32_t depthTest = Bits(drawing.test, 17, 2);
    if (depthTest == 0) {
        return;
    }
    if (depthTest > 1) {
        const std::uint32_t before = ReadPixel(depth, x, y);
        if (depthTest == 2 ? z < before : z <= before) {
            return;
        }
    }
    if (writesColour) {
        const bool blends = drawing.blends && !(drawing.blendsOnlyMarked && (colour & 0x80000000) == 0);
        const std::uint32_t before = blends || mask != 0 ? ReadPixel(frame, x, y) : 0;
        if (blends) {
            colour = Blend(drawing.alpha, drawing.clampsColours, colour, before);
        }
        WritePixel(frame, x, y, (colour & ~mask) | (before & mask));
    }
    if (writesDepth) {
        WritePixel(depth, x, y, z);
    }
}

// Calls a function with the version of DrawPixel to use.
template <typename Fill> void FillWith(const Drawing& drawing, const Fill& fill) {
    const auto with = [&](auto isCommon) {
        const Drawing copy = drawing;
        fill([&copy](int x, int y, std::uint32_t z, int u, int v, bool isSmooth) {
            DrawPixel<decltype(isCommon)::value>(copy, x, y, z, u, v, isSmooth);
        });
    };
    drawing.isCommon ? with(std::true_type{}) : with(std::false_type{});
}

// The first whole pixel at or after a position in sixteenths.
int Up(int position) {
    return (position + 15) >> 4;
}

// TEX1 chooses whether to smooth a texture by how large it looks. That comes from Q, which is lower further away: the
// texture looks smaller than it is once log2(1 / Q) * 2^L + K is above 0.
void PrepareSmoothing(Drawing& drawing, std::uint64_t tex1) {
    const std::uint32_t near = Bits(tex1, 5, 1), far = Bits(tex1, 6, 3);
    if (Bits(tex1, 2, 3) != 0 && far > 1) {
        LogUnsupported("smaller versions of a texture");
    }
    drawing.isSmoothNear = near != 0;
    drawing.isSmoothFar = far == 1 || far == 4 || far == 5;
    const double k = (Field(tex1, 32, 12) ^ 0x800) - 0x800; // in sixteenths, less than 0 with the top bit
    if (Bits(tex1, 0, 1) != 0 || drawing.usesPixels) {
        // Only K counts.
        drawing.isSmoothNear = drawing.isSmoothFar = k <= 0 ? drawing.isSmoothNear : drawing.isSmoothFar;
    }
    drawing.nearFrom = std::exp2(k / 16 / (1 << Field(tex1, 19, 2)));
}

bool IsSmooth(const Drawing& drawing, double q) {
    return std::abs(q) >= drawing.nearFrom ? drawing.isSmoothNear : drawing.isSmoothFar;
}

// Reads the registers. Returns false if they ask for something that can't be drawn.
bool Prepare(Drawing& drawing) {
    const std::uint64_t prim = registers[kPrim];
    const int context = Field(prim, 9, 1);
    drawing = {};
    drawing.tex0 = registers[kTex0 + context];
    drawing.clamp = registers[kClamp + context];
    drawing.test = registers[kTest + context];
    drawing.colour = registers[kRgbaq];
    drawing.isTextured = Bits(prim, 4, 1) != 0;
    drawing.usesPixels = Bits(prim, 8, 1) != 0;
    drawing.alpha = registers[kAlpha + context];
    drawing.blends = Bits(prim, 6, 1) != 0;
    drawing.blendsOnlyMarked = Bits(registers[kPabe], 0, 1) != 0;
    drawing.clampsColours = Bits(registers[kColClamp], 0, 1) != 0;
    const std::uint64_t frame = registers[kFrame + context];
    const std::uint64_t zbuf = registers[kZbuf + context];
    drawing.frame = {Field(frame, 0, 9) * 32, Field(frame, 16, 6), Field(frame, 24, 6)};
    drawing.mask = Bits(frame, 32, 32);
    drawing.depth = {Field(zbuf, 0, 9) * 32, drawing.frame.width, Field(zbuf, 24, 4) | 0x30};
    drawing.keepsDepth = Bits(zbuf, 32, 1) != 0;

    if (drawing.frame.format != kColour32) {
        LogUnsupported("drawing into a buffer that isn't 32-bit");
        return false;
    }
    if (drawing.depth.format != kDepth32 && drawing.depth.format != kDepth16S &&
        (!drawing.keepsDepth || Bits(drawing.test, 17, 2) > 1)) {
        LogUnsupported("a depth buffer in this format");
        return false;
    }
    if (drawing.isTextured) {
        const int format = Field(drawing.tex0, 20, 6);
        if (!IsSupported(format) || format == kDepth32 || format == kDepth16S) {
            LogUnsupported("a texture that isn't 32-bit, 8-bit or 4-bit");
            return false;
        }
        if (Bits(drawing.tex0, 35, 2) > 1) {
            LogUnsupported("a highlight on a texture");
        }
        if (Bits(drawing.clamp, 0, 2) > 1 || Bits(drawing.clamp, 2, 2) > 1) {
            LogUnsupported("a texture that repeats in part");
        }
        PrepareSmoothing(drawing, registers[kTex1 + context]);
    }
    if (Bits(prim, 5, 1) != 0) {
        LogUnsupported("fog");
    }
    if (Bits(registers[kFba + context], 0, 1) != 0) {
        LogUnsupported("marking what is drawn as opaque");
    }
    if (Bits(drawing.test, 14, 1) != 0) {
        LogUnsupported("the test of the opacity already in the picture");
    }

    drawing.isCommon = (!drawing.isTextured || Field(drawing.tex0, 20, 6) == kColour32) &&
                       drawing.depth.format == kDepth16S && Bits(drawing.test, 0, 1) == 0 && drawing.mask == 0;

    const std::uint64_t offset = registers[kXyOffset + context];
    drawing.offsetX = Field(offset, 0, 16);
    drawing.offsetY = Field(offset, 32, 16);
    const std::uint64_t scissor = registers[kScissor + context];
    drawing.left = Field(scissor, 0, 11);
    drawing.right = Field(scissor, 16, 11) + 1;
    drawing.top = Field(scissor, 32, 11);
    drawing.bottom = Field(scissor, 48, 11) + 1;
    return true;
}

// The size of the texture, which S and T are parts of.
double TextureWidth(const Drawing& drawing) {
    return 1 << std::min(Field(drawing.tex0, 26, 4), 10);
}
double TextureHeight(const Drawing& drawing) {
    return 1 << std::min(Field(drawing.tex0, 30, 4), 10);
}

// A place in a texture, in sixteenths of a pixel.
int InSixteenths(double position) {
    return static_cast<int>(std::floor(position * 16));
}

// Whether a place in a texture is one that a program could mean.
bool IsInReach(double position) {
    return std::isfinite(position) && std::abs(position) < 1 << 20;
}

void DrawSprite() {
    Drawing drawing;
    if (!Prepare(drawing)) {
        return;
    }
    // The corners can be any two opposite ones.
    const Vertex& a = vertices[0];
    const Vertex& b = vertices[1];
    const int offsetX = drawing.offsetX, offsetY = drawing.offsetY;
    const int left = std::max(Up(std::min(a.x, b.x) - offsetX), drawing.left);
    const int right = std::min(Up(std::max(a.x, b.x) - offsetX), drawing.right);
    const int top = std::max(Up(std::min(a.y, b.y) - offsetY), drawing.top);
    const int bottom = std::min(Up(std::max(a.y, b.y) - offsetY), drawing.bottom);
    if (left >= right || top >= bottom) {
        return;
    }

    // Where each corner is in the texture, in pixels.
    double u0 = a.u / 16.0, v0 = a.v / 16.0, u1 = b.u / 16.0, v1 = b.v / 16.0;
    const double q = b.q != 0 ? b.q : 1; // a sprite has the second corner's
    if (!drawing.usesPixels) {
        const double width = TextureWidth(drawing), height = TextureHeight(drawing);
        u0 = a.s / q * width;
        v0 = a.t / q * height;
        u1 = b.s / q * width;
        v1 = b.t / q * height;
    }
    if (drawing.isTextured && !(IsInReach(u0) && IsInReach(v0) && IsInReach(u1) && IsInReach(v1))) {
        return;
    }
    const bool isSmooth = drawing.isTextured && IsSmooth(drawing, q);
    const double stepU = (u1 - u0) / (b.x - a.x);
    const double stepV = (v1 - v0) / (b.y - a.y);
    FillWith(drawing, [&](const auto& draw) {
        for (int y = top; y < bottom; y++) {
            const int v = drawing.isTextured ? InSixteenths(v0 + (y * 16 + offsetY - a.y) * stepV) : 0;
            for (int x = left; x < right; x++) {
                const int u = drawing.isTextured ? InSixteenths(u0 + (x * 16 + offsetX - a.x) * stepU) : 0;
                draw(x, y, b.z, u, v, isSmooth);
            }
        }
    });
}

// Twice the area of the triangle that these make, or less than 0 if they go round the other way.
std::int64_t Area(const Vertex& a, const Vertex& b, int x, int y) {
    return static_cast<std::int64_t>(b.x - a.x) * (y - a.y) - static_cast<std::int64_t>(b.y - a.y) * (x - a.x);
}

// Draws a triangle. Its colour, which a texture is multiplied by, is the last corner's.
void DrawTriangle() {
    const std::uint64_t prim = registers[kPrim];
    if (Bits(prim, 3, 1) != 0) {
        LogUnsupported("triangles with a colour for each corner");
    }
    Drawing drawing;
    if (!Prepare(drawing)) {
        return;
    }
    const Vertex* corners[] = {&vertices[0], &vertices[1], &vertices[2]};
    std::int64_t area = Area(*corners[0], *corners[1], corners[2]->x, corners[2]->y);
    if (area == 0) {
        return;
    }
    if (area < 0) {
        std::swap(corners[1], corners[2]);
        area = -area;
    }
    const Vertex &a = *corners[0], &b = *corners[1], &c = *corners[2];
    // Triangles that share an edge don't both draw the pixels on it. They belong to the one below or to the right.
    const auto bias = [](const Vertex& from, const Vertex& to) {
        const bool isTop = from.y == to.y && to.x > from.x;
        const bool isLeft = to.y < from.y;
        return isTop || isLeft ? 0 : -1;
    };
    const int biasA = bias(b, c), biasB = bias(c, a), biasC = bias(a, b);

    // S, T and Q change evenly over the triangle. The place in the texture is S / Q and T / Q, which don't.
    const double width = TextureWidth(drawing), height = TextureHeight(drawing);
    const auto mix = [&](std::int64_t ofA, std::int64_t ofB, std::int64_t ofC, double atA, double atB, double atC) {
        return (static_cast<double>(ofA) * atA + static_cast<double>(ofB) * atB + static_cast<double>(ofC) * atC) /
               static_cast<double>(area);
    };

    const int left = std::max(Up(std::min({a.x, b.x, c.x}) - drawing.offsetX), drawing.left);
    const int right = std::min(Up(std::max({a.x, b.x, c.x}) - drawing.offsetX), drawing.right);
    const int top = std::max(Up(std::min({a.y, b.y, c.y}) - drawing.offsetY), drawing.top);
    const int bottom = std::min(Up(std::max({a.y, b.y, c.y}) - drawing.offsetY), drawing.bottom);
    FillWith(drawing, [&](const auto& draw) {
        for (int y = top; y < bottom; y++) {
            const int atY = y * 16 + drawing.offsetY;
            for (int x = left; x < right; x++) {
                const int atX = x * 16 + drawing.offsetX;
                // How much of each corner there is here.
                const std::int64_t ofA = Area(b, c, atX, atY), ofB = Area(c, a, atX, atY), ofC = Area(a, b, atX, atY);
                if (ofA + biasA < 0 || ofB + biasB < 0 || ofC + biasC < 0) {
                    continue;
                }
                std::uint32_t z = a.z;
                if (a.z != b.z || a.z != c.z) {
                    z = static_cast<std::uint32_t>(mix(ofA, ofB, ofC, a.z, b.z, c.z));
                }
                double u = 0, v = 0, q = 1;
                if (drawing.isTextured && drawing.usesPixels) {
                    u = mix(ofA, ofB, ofC, a.u, b.u, c.u) / 16;
                    v = mix(ofA, ofB, ofC, a.v, b.v, c.v) / 16;
                } else if (drawing.isTextured) {
                    q = mix(ofA, ofB, ofC, a.q, b.q, c.q);
                    u = mix(ofA, ofB, ofC, a.s, b.s, c.s) / q * width;
                    v = mix(ofA, ofB, ofC, a.t, b.t, c.t) / q * height;
                }
                if (!IsInReach(u) || !IsInReach(v)) {
                    continue;
                }
                draw(x, y, z, InSixteenths(u), InSixteenths(v), drawing.isTextured && IsSmooth(drawing, q));
            }
        }
    });
}

// Draws a shape once it has all its corners, unless the last one is written to a register that doesn't draw.
void AddVertex(int x, int y, std::uint32_t z, bool draws) {
    const std::uint32_t shape = Bits(registers[kPrim], 0, 3);
    if (shape < kTriangle || shape > kSprite) {
        LogUnsupported("points and lines");
        return;
    }
    Vertex& vertex = vertices[vertexCount];
    vertex.x = x;
    vertex.y = y;
    vertex.z = z;
    vertex.s = AsFloat(Bits(registers[kSt], 0, 32));
    vertex.t = AsFloat(Bits(registers[kSt], 32, 32));
    vertex.q = AsFloat(Bits(registers[kRgbaq], 32, 32));
    vertex.u = Field(registers[kUv], 0, 14);
    vertex.v = Field(registers[kUv], 16, 14);
    if (++vertexCount < (shape == kSprite ? 2 : 3)) {
        return;
    }
    if (draws) {
        shape == kSprite ? DrawSprite() : DrawTriangle();
    }
    // The next triangle of a strip or a fan shares two corners with this one.
    vertexCount = shape == kTriangleStrip || shape == kTriangleFan ? 2 : 0;
    if (shape == kTriangleStrip) {
        vertices[0] = vertices[1];
    }
    if (vertexCount != 0) {
        vertices[1] = vertices[2];
    }
}

void StartImage() {
    imageWidth = 0;
    if (Bits(registers[kTrxDir], 0, 2) == 3) {
        return;
    }
    if (Bits(registers[kTrxDir], 0, 2) != 0) {
        LogUnsupported("copying an image out of or inside video memory");
        return;
    }
    const std::uint64_t buffer = registers[kBitBltBuf];
    target = {Field(buffer, 32, 14), Field(buffer, 48, 6), Field(buffer, 56, 6)};
    if (!IsSupported(target.format)) {
        LogUnsupported("copying an image that isn't 32-bit, 8-bit or 4-bit");
        return;
    }
    imageX = Field(registers[kTrxPos], 32, 11);
    imageY = Field(registers[kTrxPos], 48, 11);
    imageWidth = Field(registers[kTrxReg], 0, 12);
    imageHeight = Field(registers[kTrxReg], 32, 12);
    imagePosition = 0;
}

} // namespace

void LogUnsupported(const char* what) {
    static std::set<std::string> logged;
    if (logged.insert(what).second) {
        SDL_LogWarn(SDL_LOG_CATEGORY_VIDEO, "Graphics: %s isn't supported yet", what);
    }
}

void WriteImage(std::uint64_t data) {
    if (imageWidth == 0) {
        return;
    }
    const int bits = target.format == kIndexed4 ? 4 : target.format == kIndexed8 ? 8 : 32;
    for (int shift = 0; shift < 64 && imagePosition < imageWidth * imageHeight; shift += bits) {
        const int x = (imageX + imagePosition % imageWidth) % 2048;
        const int y = (imageY + imagePosition / imageWidth) % 2048;
        WritePixel(target, x, y, Bits(data, shift, bits));
        imagePosition++;
    }
}

void WriteRegister(int number, unsigned long long value) {
    if (number < 0 || number >= kRegisters) {
        return;
    }
    registers[number] = value;
    switch (number) {
    case kPrim:
        vertexCount = 0;
        break;
    case kXyz2:
    case kXyz3:
        AddVertex(Field(value, 0, 16), Field(value, 16, 16), Bits(value, 32, 32), number == kXyz2);
        break;
    case kXyzf2:
    case kXyzf3:
        AddVertex(Field(value, 0, 16), Field(value, 16, 16), Bits(value, 32, 24), number == kXyzf2);
        break;
    case kTex0:
    case kTex0 + 1:
        LoadPalette(value);
        break;
    case kPrModeCont:
        if ((value & 1) == 0) {
            LogUnsupported("drawing modes apart from the shape");
        }
        break;
    case kTrxDir:
        StartImage();
        break;
    case kHwReg:
        WriteImage(value);
        break;
    default:
        break;
    }
}

void ResetGraphics() {
    ClearVideoMemory();
    std::memset(registers, 0, sizeof(registers));
    std::memset(palette, 0, sizeof(palette));
    registers[kPrModeCont] = 1;
    registers[kColClamp] = 1;
    vertexCount = 0;
    imageWidth = 0;
    ResetPackets();
    ResetDisplay();
}

} // namespace Ps2Host
