#include "graphics/chip.h"

#include <algorithm>
#include <bit>
#include <climits>
#include <cmath>
#include <cstring>
#include <set>
#include <string>
#include <utility>

#include <SDL3/SDL.h>

#include "graphics/memory.h"
#include "graphics/renderer.h"
#include "graphics/vector_unit.h"
#include "graphics/vif.h"
#include "ps2host/graphics.h"

namespace Ps2Host {
namespace {

constexpr int kRegisters = 0x80;

// The shapes that PRIM can choose.
enum Primitive { kPoint, kLine, kLineStrip, kTriangle, kTriangleStrip, kTriangleFan, kSprite };

std::uint64_t registers[kRegisters];

struct Vertex {
    int x, y; // in sixteenths of a pixel
    std::uint32_t z;
    std::uint32_t colour;
    std::uint32_t fog; // how much of the colour it leaves
    float s, t, q;
    int u, v; // in sixteenths of a pixel of the texture
};
Vertex vertices[3];
int vertexCount;

// The palette that the last write to TEX0 loaded.
std::uint32_t palette[256];

// A rectangle of video memory that is copied to or from. Its pixels have numbers, row by row. One that goes over the
// edge comes back in on the other side.
struct Image {
    Buffer buffer;
    int x, y, width, height;

    int Count() const {
        return width * height;
    }
    Area GetArea() const {
        return x + width <= 2048 && y + height <= 2048 ? Area{x, y, x + width, y + height} : Area{0, 0, 2048, 2048};
    }
    std::uint32_t Read(int number) const {
        return ReadPixel(buffer, (x + number % width) % 2048, (y + number / width) % 2048);
    }
    void Write(int number, std::uint32_t value) const {
        WritePixel(buffer, (x + number % width) % 2048, (y + number / width) % 2048, value);
    }
};

// The image on its way into video memory, and the one on its way out. Without a width there's none.
Image arriving, leaving;
int arrived;        // pixels so far
std::uint32_t rest; // the bits of a pixel that the last 64 bits had a part of
int restBits;
long long left; // bits so far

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
    const int bits = PixelBits(Field(tex0, 20, 6));
    if ((bits != 8 && bits != 4) || Bits(tex0, 61, 3) == 0) {
        return;
    }
    if (Field(tex0, 51, 4) != kColour32 || Bits(tex0, 55, 1) != 0) {
        LogUnsupported("a palette that isn't 32-bit or is in one row");
        return;
    }
    const Buffer buffer = {Field(tex0, 37, 14), 1, kColour32};
    const int first = Field(tex0, 56, 5) * 16;
    const int count = 1 << bits;
    GetRenderer().BeforeRead(buffer, {0, 0, 16, bits == 8 ? 16 : 2});
    for (int i = 0; i < count; i++) {
        const int x = (i & 7) | (i >> 1 & 8);
        const int y = (i >> 3 & 1) | (i >> 4 & 14);
        palette[(first + i) & 0xFF] = ReadPixel(buffer, x, y);
    }
}

// TEX1 chooses whether to smooth a texture by how large it looks. That comes from Q, which is lower further away: the
// texture looks smaller than it is once log2(1 / Q) * 2^L + K is above 0.
void PrepareSmoothing(Shape& shape, std::uint64_t tex1) {
    const std::uint32_t near = Bits(tex1, 5, 1), far = Bits(tex1, 6, 3);
    if (Bits(tex1, 2, 3) != 0 && far > 1) {
        LogUnsupported("smaller versions of a texture");
    }
    bool isSmoothNear = near != 0, isSmoothFar = far == 1 || far == 4 || far == 5;
    const double k = (Field(tex1, 32, 12) ^ 0x800) - 0x800; // in sixteenths, less than 0 with the top bit
    if (Bits(tex1, 0, 1) != 0 || Bits(registers[kPrim], 8, 1) != 0) {
        // Only K counts.
        isSmoothNear = isSmoothFar = k <= 0 ? isSmoothNear : isSmoothFar;
    }
    shape.nearFrom = static_cast<float>(std::exp2(k / 16 / (1 << Field(tex1, 19, 2))));
    shape.flags |= (isSmoothNear ? SHAPE_SMOOTH_NEAR : 0) | (isSmoothFar ? SHAPE_SMOOTH_FAR : 0);
}

// CLAMP chooses what the places outside of a texture stand for, by itself in each direction: the texture repeats, its
// last pixels go on, those of a part of it do, or the part repeats.
void PrepareWrapping(Shape& shape, std::uint64_t clamp) {
    const auto choose = [&](std::uint32_t mode, int low, int high, std::uint32_t sizeLog, std::uint32_t clampFlag,
                            int (&wrap)[2]) {
        const int last = (1 << sizeLog) - 1;
        wrap[0] = mode == 0 ? last : mode == 1 ? 0 : low;
        wrap[1] = mode == 0 ? 0 : mode == 1 ? last : high;
        shape.flags |= mode == 1 || mode == 2 ? clampFlag : 0;
    };
    choose(Bits(clamp, 0, 2), Field(clamp, 4, 10), Field(clamp, 14, 10), shape.widthLog, SHAPE_CLAMP_U, shape.wrapU);
    choose(Bits(clamp, 2, 2), Field(clamp, 24, 10), Field(clamp, 34, 10), shape.heightLog, SHAPE_CLAMP_V, shape.wrapV);
}

// Reads the registers. Returns false if they ask for something that can't be drawn.
bool Prepare(Drawing& drawing) {
    const std::uint64_t prim = registers[kPrim];
    const int context = Field(prim, 9, 1);
    drawing = {};
    Shape& shape = drawing.shape;
    const std::uint64_t tex0 = registers[kTex0 + context], clamp = registers[kClamp + context];
    const std::uint64_t alpha = registers[kAlpha + context];
    const std::uint64_t frame = registers[kFrame + context], zbuf = registers[kZbuf + context];
    const bool isTextured = Bits(prim, 4, 1) != 0, keepsDepth = Bits(zbuf, 32, 1) != 0;
    shape.test = Bits(registers[kTest + context], 0, 19);
    shape.colour = Bits(registers[kRgbaq], 0, 32);
    shape.alpha = Bits(alpha, 0, 8);
    shape.fixedAlpha = Bits(alpha, 32, 8);
    shape.mask = Bits(frame, 32, 32);
    drawing.frame = {Field(frame, 0, 9) * 32, Field(frame, 16, 6), Field(frame, 24, 6)};
    drawing.depth = {Field(zbuf, 0, 9) * 32, drawing.frame.width, Field(zbuf, 24, 4) | 0x30};
    drawing.usesDepth = !keepsDepth || Bits(shape.test, 17, 2) > 1;
    shape.flags = (keepsDepth ? SHAPE_KEEPS_DEPTH : 0) | (Bits(prim, 6, 1) != 0 ? SHAPE_BLENDS : 0) |
                  (Bits(registers[kPabe], 0, 1) != 0 ? SHAPE_BLENDS_MARKED : 0) |
                  (Bits(registers[kColClamp], 0, 1) != 0 ? SHAPE_CLAMPS_COLOURS : 0) |
                  (Bits(registers[kFba + context], 0, 1) != 0 ? SHAPE_OPAQUE : 0) |
                  (Bits(prim, 5, 1) != 0 ? SHAPE_FOGGED : 0);
    shape.fogColour = Bits(registers[kFogCol], 0, 24);

    const int frameBits = PixelBits(drawing.frame.format), depthBits = PixelBits(drawing.depth.format);
    if (frameBits < 16 || (depthBits == 0 && drawing.usesDepth)) {
        LogUnsupported("a buffer to draw in or a depth buffer in a format that isn't meant for it");
        return false;
    }
    shape.flags |= frameBits == 16 ? SHAPE_COLOUR_16 : frameBits == 24 ? SHAPE_COLOUR_24 : 0;
    shape.mostDepth = depthBits == 0 ? 0 : 0xFFFFFFFF >> (32 - depthBits);
    if (isTextured) {
        drawing.texture = {Field(tex0, 0, 14), Field(tex0, 14, 6), Field(tex0, 20, 6)};
        const int bits = PixelBits(drawing.texture.format);
        if (bits == 0) {
            LogUnsupported("a texture in a format that there isn't");
            return false;
        }
        if (Bits(tex0, 35, 2) > 1) {
            LogUnsupported("a highlight on a texture");
        }
        shape.widthLog = std::min(Bits(tex0, 26, 4), 10u);
        shape.heightLog = std::min(Bits(tex0, 30, 4), 10u);
        shape.flags |= SHAPE_TEXTURED | (Bits(tex0, 34, 1) != 0 ? SHAPE_TEXTURE_ALPHA : 0) |
                       (Bits(tex0, 35, 2) == 1 ? SHAPE_DECAL : 0);
        PrepareWrapping(shape, clamp);
        drawing.firstColour = bits == 4 ? Field(tex0, 56, 5) * 16 : 0;
        drawing.palette = palette;
        const std::uint64_t texa = registers[kTexa];
        drawing.opacityClear = Bits(texa, 0, 8);
        drawing.opacitySet = Bits(texa, 32, 8);
        drawing.hidesBlack = Bits(texa, 15, 1) != 0;
        PrepareSmoothing(shape, registers[kTex1 + context]);
    }
    if (Bits(prim, 7, 1) != 0) {
        LogUnsupported("smoothing the edges of a shape");
    }
    return true;
}

// Puts the corners into a shape, and works out which pixels it can cover. Returns false if there are none.
bool Place(Shape& shape, const Vertex* const* corners, int count) {
    const int context = Field(registers[kPrim], 9, 1);
    const std::uint64_t offset = registers[kXyOffset + context], scissor = registers[kScissor + context];
    int left = INT_MAX, top = INT_MAX, right = INT_MIN, bottom = INT_MIN;
    for (int i = 0; i < count; i++) {
        shape.x[i] = corners[i]->x - Field(offset, 0, 16);
        shape.y[i] = corners[i]->y - Field(offset, 32, 16);
        left = std::min(left, shape.x[i]);
        right = std::max(right, shape.x[i]);
        top = std::min(top, shape.y[i]);
        bottom = std::max(bottom, shape.y[i]);
    }
    left = std::max(left, Field(scissor, 0, 11) * 16);
    right = std::min(right, (Field(scissor, 16, 11) + 1) * 16);
    top = std::max(top, Field(scissor, 32, 11) * 16);
    bottom = std::min(bottom, (Field(scissor, 48, 11) + 1) * 16);
    const Scale scale = GetRenderer().GetScale();
    shape.left = FirstPixel(left, scale.across);
    shape.right = FirstPixel(right, scale.across);
    shape.top = FirstPixel(top, scale.down);
    shape.bottom = FirstPixel(bottom, scale.down);
    return shape.left < shape.right && shape.top < shape.bottom;
}

// Which pixels a texture is read from in one direction, between two places in it.
void FindUsed(double from, double to, const int (&wrap)[2], bool clamps, int& first, int& end) {
    // One more on each side, for smoothing.
    const double low = std::floor(std::min(from, to)) - 1, high = std::floor(std::max(from, to)) + 2;
    if (clamps) {
        // If the first place is after the last one, every place stands for one of the two.
        const bool isTurned = wrap[0] > wrap[1];
        const double lowest = std::min(wrap[0], wrap[1]), highest = std::max(wrap[0], wrap[1]);
        first = static_cast<int>(isTurned ? lowest : std::clamp(low, lowest, highest));
        end = static_cast<int>(isTurned ? highest + 1 : std::clamp(high, first + 1.0, highest + 1));
        return;
    }
    first = wrap[1];
    end = (wrap[0] | wrap[1]) + 1;
    // The whole texture repeats, but not in between.
    if (first == 0 && std::has_single_bit(static_cast<unsigned int>(end)) && low >= 0 && high <= end) {
        first = static_cast<int>(low);
        end = static_cast<int>(high);
    }
}

// The same in both directions.
void FindUsed(Drawing& drawing, double u0, double u1, double v0, double v1) {
    const Shape& shape = drawing.shape;
    FindUsed(u0, u1, shape.wrapU, (shape.flags & SHAPE_CLAMP_U) != 0, drawing.used.left, drawing.used.right);
    FindUsed(v0, v1, shape.wrapV, (shape.flags & SHAPE_CLAMP_V) != 0, drawing.used.top, drawing.used.bottom);
}

// Whether a place in a texture is one that a program could mean.
bool IsInReach(double position) {
    return std::isfinite(position) && std::abs(position) < 1 << 20;
}

// Draws a rectangle. The corners can be any two opposite ones. It has the second one's depth, colour and fog.
void DrawSprite(const Vertex& a, const Vertex& b) {
    Drawing drawing;
    if (!Prepare(drawing)) {
        return;
    }
    Shape& shape = drawing.shape;
    const Vertex* const corners[] = {&a, &b};
    shape.flags |= SHAPE_SPRITE;
    shape.z = b.z;
    shape.fog = b.fog;
    if (!Place(shape, corners, 2)) {
        return;
    }
    if ((shape.flags & SHAPE_TEXTURED) != 0) {
        // Where each corner is in the texture, in pixels.
        double u0 = a.u / 16.0, v0 = a.v / 16.0, u1 = b.u / 16.0, v1 = b.v / 16.0;
        const double q = b.q != 0 ? b.q : 1; // a sprite has the second corner's
        if (Bits(registers[kPrim], 8, 1) == 0) {
            const double width = 1 << shape.widthLog, height = 1 << shape.heightLog;
            u0 = a.s / q * width;
            v0 = a.t / q * height;
            u1 = b.s / q * width;
            v1 = b.t / q * height;
            if (std::abs(q) < shape.nearFrom) {
                shape.flags &= ~SHAPE_SMOOTH_NEAR;
                shape.flags |= (shape.flags & SHAPE_SMOOTH_FAR) != 0 ? SHAPE_SMOOTH_NEAR : 0;
            }
        }
        if (!(IsInReach(u0) && IsInReach(v0) && IsInReach(u1) && IsInReach(v1))) {
            return;
        }
        shape.s = static_cast<float>(u0);
        shape.t = static_cast<float>(v0);
        shape.sAcross = static_cast<float>((u1 - u0) / (b.x - a.x));
        shape.tDown = static_cast<float>((v1 - v0) / (b.y - a.y));
        FindUsed(drawing, u0, u1, v0, v1);
    }
    GetRenderer().Draw(drawing);
}

// Draws a triangle. Unless each corner has its own colour, it's the last one's.
void DrawTriangle(const Vertex& a, const Vertex& b, const Vertex& c) {
    const std::uint64_t prim = registers[kPrim];
    Drawing drawing;
    if (!Prepare(drawing)) {
        return;
    }
    Shape& shape = drawing.shape;
    const Vertex* corners[] = {&a, &b, &c};
    const auto difference = [&](int i, int Vertex::* member) {
        return static_cast<std::int64_t>(corners[i]->*member) - corners[0]->*member;
    };
    std::int64_t area =
        difference(1, &Vertex::x) * difference(2, &Vertex::y) - difference(1, &Vertex::y) * difference(2, &Vertex::x);
    if (area == 0) {
        return;
    }
    if (area < 0) {
        std::swap(corners[1], corners[2]);
        area = -area;
    }
    if (!Place(shape, corners, 3)) {
        return;
    }

    // What changes evenly over the triangle: how much more there is of it to the right and down.
    const double x1 = static_cast<double>(difference(1, &Vertex::x)),
                 y1 = static_cast<double>(difference(1, &Vertex::y));
    const double x2 = static_cast<double>(difference(2, &Vertex::x)),
                 y2 = static_cast<double>(difference(2, &Vertex::y));
    const auto slope = [&](const auto& at, float& across, float& down) {
        const double more1 = at(*corners[1]) - at(*corners[0]), more2 = at(*corners[2]) - at(*corners[0]);
        across = static_cast<float>((more1 * y2 - more2 * y1) / static_cast<double>(area));
        down = static_cast<float>((more2 * x1 - more1 * x2) / static_cast<double>(area));
    };
    shape.z = corners[0]->z;
    slope([](const Vertex& corner) { return static_cast<double>(corner.z); }, shape.zAcross, shape.zDown);
    if (Bits(prim, 3, 1) != 0 && (a.colour != b.colour || b.colour != c.colour)) {
        shape.flags |= SHAPE_SHADED;
        shape.colour = corners[0]->colour;
        for (uint i = 0; i < 4; i++) {
            slope([i](const Vertex& corner) { return static_cast<double>(Part(corner.colour, i)); },
                  shape.partsAcross[i], shape.partsDown[i]);
        }
    }
    shape.fog = corners[0]->fog;
    slope([](const Vertex& corner) { return static_cast<double>(corner.fog); }, shape.partsAcross[4],
          shape.partsDown[4]);
    if ((shape.flags & SHAPE_TEXTURED) != 0) {
        // S, T and Q change evenly. The place in the texture is S / Q and T / Q, which don't.
        const bool usesPixels = Bits(prim, 8, 1) != 0;
        const double width = 1 << shape.widthLog, height = 1 << shape.heightLog;
        const auto s = [&](const Vertex& corner) { return usesPixels ? corner.u / 16.0 : corner.s * width; };
        const auto t = [&](const Vertex& corner) { return usesPixels ? corner.v / 16.0 : corner.t * height; };
        const auto q = [&](const Vertex& corner) { return usesPixels ? 1.0 : static_cast<double>(corner.q); };
        shape.flags |= usesPixels ? 0 : SHAPE_PERSPECTIVE;
        shape.s = static_cast<float>(s(*corners[0]));
        shape.t = static_cast<float>(t(*corners[0]));
        shape.q = static_cast<float>(q(*corners[0]));
        slope(s, shape.sAcross, shape.sDown);
        slope(t, shape.tAcross, shape.tDown);
        slope(q, shape.qAcross, shape.qDown);
        double u[2] = {INFINITY, -INFINITY}, v[2] = {INFINITY, -INFINITY};
        bool isKnown = true;
        for (const Vertex* corner : corners) {
            const double atU = s(*corner) / q(*corner), atV = t(*corner) / q(*corner);
            // With Q on both sides of 0, places in between can be anywhere.
            isKnown = isKnown && IsInReach(atU) && IsInReach(atV) && (q(*corner) > 0) == (q(*corners[0]) > 0);
            u[0] = std::min(u[0], atU);
            u[1] = std::max(u[1], atU);
            v[0] = std::min(v[0], atV);
            v[1] = std::max(v[1], atV);
        }
        const double far = 1 << 20;
        isKnown ? FindUsed(drawing, u[0], u[1], v[0], v[1]) : FindUsed(drawing, -far, far, -far, far);
    }
    GetRenderer().Draw(drawing);
}

// Draws a line as two triangles, which cover one pixel of each column that it crosses, or of each row if it's steep:
// the nearest one. The pixel that it ends in is left to the next line of a strip.
void DrawLine(const Vertex& from, const Vertex& to) {
    const int across = to.x - from.x, down = to.y - from.y;
    const bool isSteep = std::abs(down) > std::abs(across);
    int Vertex::* const along = isSteep ? &Vertex::y : &Vertex::x;
    int Vertex::* const thick = isSteep ? &Vertex::x : &Vertex::y;
    // A triangle has the pixels on its left and top edges, and not the ones on the others. Moving the line by a
    // sixteenth turns that around, if it starts at the right or the bottom.
    const int turn = to.*along < from.*along ? 1 : 0;
    Vertex corners[4] = {from, from, to, to};
    for (int i = 0; i < 4; i++) {
        corners[i].*along += turn;
        corners[i].*thick += i % 2 == 0 ? -8 : 8;
    }
    DrawTriangle(corners[0], corners[1], corners[2]);
    DrawTriangle(corners[1], corners[2], corners[3]);
}

// Draws the pixel that is nearest.
void DrawPoint(const Vertex& at) {
    Vertex corners[2] = {at, at};
    corners[0].x -= 8;
    corners[0].y -= 8;
    corners[1].x += 8;
    corners[1].y += 8;
    DrawSprite(corners[0], corners[1]);
}

void DrawShape(std::uint32_t shape) {
    switch (shape) {
    case kPoint:
        DrawPoint(vertices[0]);
        break;
    case kLine:
    case kLineStrip:
        DrawLine(vertices[0], vertices[1]);
        break;
    case kSprite:
        DrawSprite(vertices[0], vertices[1]);
        break;
    default:
        DrawTriangle(vertices[0], vertices[1], vertices[2]);
        break;
    }
}

// Draws a shape once it has all its corners, unless the last one is written to a register that doesn't draw.
void AddVertex(std::uint64_t place, std::uint32_t z, bool draws) {
    constexpr int kCorners[] = {1, 2, 2, 3, 3, 3, 2};
    const std::uint32_t shape = Bits(registers[kPrim], 0, 3);
    if (shape > kSprite) {
        return;
    }
    Vertex& vertex = vertices[vertexCount];
    vertex.x = Field(place, 0, 16);
    vertex.y = Field(place, 16, 16);
    vertex.z = z;
    vertex.colour = Bits(registers[kRgbaq], 0, 32);
    vertex.fog = Bits(registers[kFog], 56, 8);
    vertex.s = AsFloat(Bits(registers[kSt], 0, 32));
    vertex.t = AsFloat(Bits(registers[kSt], 32, 32));
    vertex.q = AsFloat(Bits(registers[kRgbaq], 32, 32));
    vertex.u = Field(registers[kUv], 0, 14);
    vertex.v = Field(registers[kUv], 16, 14);
    if (++vertexCount < kCorners[shape]) {
        return;
    }
    if (draws) {
        DrawShape(shape);
    }
    // The next shape of a strip or a fan shares corners with this one.
    vertexCount = 0;
    if (shape == kLineStrip || shape == kTriangleStrip) {
        vertices[vertexCount++] = vertices[1];
    } else if (shape == kTriangleFan) {
        vertexCount++;
    }
    if (shape == kTriangleStrip || shape == kTriangleFan) {
        vertices[vertexCount++] = vertices[2];
    }
}

// The image that a copy comes from, or the one that it goes to.
Image GetImage(bool isTarget) {
    const std::uint64_t buffer = registers[kBitBltBuf] >> (isTarget ? 32 : 0);
    const std::uint64_t position = registers[kTrxPos] >> (isTarget ? 32 : 0), size = registers[kTrxReg];
    return {{Field(buffer, 0, 14), Field(buffer, 16, 6), Field(buffer, 24, 6)},
            Field(position, 0, 11),
            Field(position, 16, 11),
            Field(size, 0, 12),
            Field(size, 32, 12)};
}

void StartImage() {
    enum { kInto, kOutOf, kInside, kNone };
    arriving.width = leaving.width = 0;
    const std::uint32_t direction = Bits(registers[kTrxDir], 0, 2);
    const Image source = GetImage(false), target = GetImage(true);
    if (direction == kNone || target.Count() == 0) {
        return;
    }
    const int sourceBits = PixelBits(source.buffer.format), targetBits = PixelBits(target.buffer.format);
    if ((direction != kInto && sourceBits == 0) || (direction != kOutOf && targetBits == 0) ||
        (direction == kInside && sourceBits != targetBits)) {
        LogUnsupported("copying an image in a format that there isn't, or to one with pixels of another size");
        return;
    }
    if (direction != kInto) {
        GetRenderer().BeforeRead(source.buffer, source.GetArea());
    }
    if (direction != kOutOf) {
        GetRenderer().BeforeWrite(target.buffer, target.GetArea());
    }
    if (direction == kInto) {
        arriving = target;
        arrived = 0;
        rest = 0;
        restBits = 0;
    } else if (direction == kOutOf) {
        leaving = source;
        left = 0;
    } else {
        // Programs choose the corner to start in, for images that overlap.
        const bool startsBelow = Bits(registers[kTrxPos], 59, 1) != 0;
        const bool startsRight = Bits(registers[kTrxPos], 60, 1) != 0;
        for (int i = 0; i < target.Count(); i++) {
            const int column = i % target.width, row = i / target.width;
            const int number = (startsBelow ? target.height - 1 - row : row) * target.width +
                               (startsRight ? target.width - 1 - column : column);
            target.Write(number, source.Read(number));
        }
    }
}

} // namespace

void LogUnsupported(const char* what) {
    static std::set<std::string> logged;
    if (logged.insert(what).second) {
        SDL_LogWarn(SDL_LOG_CATEGORY_VIDEO, "Graphics: %s isn't supported yet", what);
    }
}

void WriteImage(std::uint64_t data) {
    if (arriving.width == 0) {
        return;
    }
    const int bits = PixelBits(arriving.buffer.format);
    for (int taken = 0; taken < 64 && arrived < arriving.Count(); arrived++) {
        // Pixels of 24 bits don't end where the 64 bits do.
        const int missing = bits - restBits;
        if (taken + missing > 64) {
            rest |= Bits(data, taken, 64 - taken) << restBits;
            restBits += 64 - taken;
            return;
        }
        arriving.Write(arrived, rest | Bits(data, taken, missing) << restBits);
        taken += missing;
        rest = 0;
        restBits = 0;
    }
}

void ReadImage(void* to, std::size_t size) {
    if (leaving.width == 0) {
        return;
    }
    const int bits = PixelBits(leaving.buffer.format);
    std::uint8_t* next = static_cast<std::uint8_t*>(to);
    for (; size > 0 && left < static_cast<long long>(leaving.Count()) * bits; size--, left += 8) {
        const int number = static_cast<int>(left / bits);
        std::uint32_t value = leaving.Read(number) >> (left % bits);
        if (bits == 4 && number + 1 < leaving.Count()) {
            value |= leaving.Read(number + 1) << 4;
        }
        *next++ = static_cast<std::uint8_t>(value);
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
        AddVertex(value, Bits(value, 32, 32), number == kXyz2);
        break;
    case kXyzf2:
    case kXyzf3:
        // The fog is in the same bits of FOG, which corners without their own use.
        registers[kFog] = value;
        AddVertex(value, Bits(value, 32, 24), number == kXyzf2);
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
    arriving.width = leaving.width = 0;
    GetRenderer().Reset();
    ResetPackets();
    ResetVif();
    ResetVectorUnit();
    ResetDisplay();
}

} // namespace Ps2Host
