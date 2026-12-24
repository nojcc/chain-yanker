#include "graphics/chip.h"

#include <algorithm>
#include <cmath>
#include <cstring>
#include <set>
#include <string>
#include <vector>

#include <SDL3/SDL.h>

#include "graphics/memory.h"
#include "ps2host/graphics.h"
#include "ps2host/video.h"

namespace Ps2Host {
namespace {

constexpr int kRegisters = 0x80;
constexpr int kSprite = 6;

std::uint64_t registers[kRegisters];

struct Vertex {
    int x, y; // in sixteenths of a pixel
    std::uint32_t z;
    float s, t, q;
    int u, v; // in sixteenths of a pixel of the texture
};
Vertex vertices[2];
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

std::uint32_t ReadTexture(std::uint64_t tex0, std::uint64_t clamp, int u, int v) {
    const Buffer buffer = {Field(tex0, 0, 14), Field(tex0, 14, 6), Field(tex0, 20, 6)};
    u = Wrap(u, 1 << std::min(Field(tex0, 26, 4), 10), Field(clamp, 0, 2));
    v = Wrap(v, 1 << std::min(Field(tex0, 30, 4), 10), Field(clamp, 2, 2));
    const std::uint32_t value = ReadPixel(buffer, u, v);
    if (buffer.format == kColour32) {
        return value;
    }
    return palette[buffer.format == kIndexed8 ? value : (value + Bits(tex0, 56, 5) * 16) & 0xFF];
}

// 0x80 times a colour leaves it as it is.
std::uint32_t Modulate(std::uint32_t texture, std::uint32_t colour) {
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

// The registers that a sprite is drawn with.
struct Drawing {
    std::uint64_t tex0, clamp, test, colour;
    bool isTextured, usesPixels;
    Buffer frame, depth;
    std::uint32_t mask; // bits of the picture that stay as they are
    bool keepsDepth;
};

void DrawPixel(const Drawing& drawing, int x, int y, std::uint32_t z, int u, int v) {
    std::uint32_t colour = Bits(drawing.colour, 0, 32);
    if (drawing.isTextured) {
        const std::uint32_t texture = ReadTexture(drawing.tex0, drawing.clamp, u, v);
        const std::uint32_t vertexAlpha = colour & 0xFF000000;
        const bool isDecal = Bits(drawing.tex0, 35, 2) == 1;
        colour = isDecal ? texture : Modulate(texture, colour);
        if (Bits(drawing.tex0, 34, 1) == 0) {
            colour = (colour & 0xFFFFFF) | vertexAlpha;
        }
    }

    std::uint32_t mask = drawing.mask;
    bool writesColour = true;
    bool writesDepth = !drawing.keepsDepth;
    if (Bits(drawing.test, 0, 1) != 0 && !PassesAlphaTest(drawing.test, colour >> 24)) {
        const std::uint32_t failure = Bits(drawing.test, 12, 2);
        writesColour = failure == 1 || failure == 3;
        writesDepth = writesDepth && failure == 2;
        mask |= failure == 3 ? 0xFF000000 : 0;
    }
    const std::uint32_t depthTest = Bits(drawing.test, 17, 2);
    if (depthTest == 0) {
        return;
    }
    if (depthTest > 1) {
        const std::uint32_t before = ReadPixel(drawing.depth, x, y);
        if (depthTest == 2 ? z < before : z <= before) {
            return;
        }
    }
    if (writesColour) {
        const std::uint32_t before = mask != 0 ? ReadPixel(drawing.frame, x, y) : 0;
        WritePixel(drawing.frame, x, y, (colour & ~mask) | (before & mask));
    }
    if (writesDepth) {
        WritePixel(drawing.depth, x, y, z);
    }
}

// The first whole pixel at or after a position in sixteenths.
int Up(int position) {
    return (position + 15) >> 4;
}

void DrawSprite() {
    const std::uint64_t prim = registers[kPrim];
    const int context = Field(prim, 9, 1);
    Drawing drawing = {};
    drawing.tex0 = registers[kTex0 + context];
    drawing.clamp = registers[kClamp + context];
    drawing.test = registers[kTest + context];
    drawing.colour = registers[kRgbaq];
    drawing.isTextured = Bits(prim, 4, 1) != 0;
    drawing.usesPixels = Bits(prim, 8, 1) != 0;
    const std::uint64_t frame = registers[kFrame + context];
    const std::uint64_t zbuf = registers[kZbuf + context];
    drawing.frame = {Field(frame, 0, 9) * 32, Field(frame, 16, 6), Field(frame, 24, 6)};
    drawing.mask = Bits(frame, 32, 32);
    drawing.depth = {Field(zbuf, 0, 9) * 32, drawing.frame.width, Field(zbuf, 24, 4) | 0x30};
    drawing.keepsDepth = Bits(zbuf, 32, 1) != 0;

    if (drawing.frame.format != kColour32) {
        LogUnsupported("drawing into a buffer that isn't 32-bit");
        return;
    }
    if (drawing.depth.format != kDepth32 && (!drawing.keepsDepth || Bits(drawing.test, 17, 2) > 1)) {
        LogUnsupported("a depth buffer that isn't 32-bit");
        return;
    }
    if (drawing.isTextured) {
        const int format = Field(drawing.tex0, 20, 6);
        if (!IsSupported(format) || format == kDepth32) {
            LogUnsupported("a texture that isn't 32-bit, 8-bit or 4-bit");
            return;
        }
        if (Bits(drawing.tex0, 35, 2) > 1) {
            LogUnsupported("a highlight on a texture");
        }
        if (Bits(drawing.clamp, 0, 2) > 1 || Bits(drawing.clamp, 2, 2) > 1) {
            LogUnsupported("a texture that repeats in part");
        }
        if (Bits(registers[kTex1 + context], 5, 1) != 0) {
            LogUnsupported("smooth textures");
        }
    }
    if (Bits(prim, 5, 1) != 0) {
        LogUnsupported("fog");
    }
    if (Bits(prim, 6, 1) != 0) {
        LogUnsupported("blending");
    }
    if (Bits(drawing.test, 14, 1) != 0) {
        LogUnsupported("the test of the opacity already in the picture");
    }

    // The corners can be any two opposite ones.
    const Vertex& a = vertices[0];
    const Vertex& b = vertices[1];
    const std::uint64_t offset = registers[kXyOffset + context];
    const int offsetX = Field(offset, 0, 16);
    const int offsetY = Field(offset, 32, 16);
    const std::uint64_t scissor = registers[kScissor + context];
    const int left = std::max(Up(std::min(a.x, b.x) - offsetX), Field(scissor, 0, 11));
    const int right = std::min(Up(std::max(a.x, b.x) - offsetX), Field(scissor, 16, 11) + 1);
    const int top = std::max(Up(std::min(a.y, b.y) - offsetY), Field(scissor, 32, 11));
    const int bottom = std::min(Up(std::max(a.y, b.y) - offsetY), Field(scissor, 48, 11) + 1);
    if (left >= right || top >= bottom) {
        return;
    }

    // Where each corner is in the texture, in pixels.
    double u0 = a.u / 16.0, v0 = a.v / 16.0, u1 = b.u / 16.0, v1 = b.v / 16.0;
    if (!drawing.usesPixels) {
        const double width = 1 << std::min(Field(drawing.tex0, 26, 4), 10);
        const double height = 1 << std::min(Field(drawing.tex0, 30, 4), 10);
        const double q = b.q != 0 ? b.q : 1; // a sprite has the second corner's
        u0 = a.s / q * width;
        v0 = a.t / q * height;
        u1 = b.s / q * width;
        v1 = b.t / q * height;
    }
    const auto within = [](double value) { return std::isfinite(value) && std::abs(value) < 1 << 20; };
    if (drawing.isTextured && !(within(u0) && within(v0) && within(u1) && within(v1))) {
        return;
    }
    const double stepU = (u1 - u0) / (b.x - a.x);
    const double stepV = (v1 - v0) / (b.y - a.y);
    for (int y = top; y < bottom; y++) {
        const int v = drawing.isTextured ? static_cast<int>(std::floor(v0 + (y * 16 + offsetY - a.y) * stepV)) : 0;
        for (int x = left; x < right; x++) {
            const int u = drawing.isTextured ? static_cast<int>(std::floor(u0 + (x * 16 + offsetX - a.x) * stepU)) : 0;
            DrawPixel(drawing, x, y, b.z, u, v);
        }
    }
}

// Every second corner draws a sprite, unless it's written to a register that doesn't draw.
void AddVertex(int x, int y, std::uint32_t z, bool draws) {
    if (Bits(registers[kPrim], 0, 3) != kSprite) {
        LogUnsupported("points, lines and triangles");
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
    if (++vertexCount == 2) {
        vertexCount = 0;
        if (draws) {
            DrawSprite();
        }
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

void ShowFrame(int address, int bufferWidth, int width, int height) {
    if (width <= 0 || height <= 0 || width > 2048 || height > 2048) {
        return;
    }
    const Buffer buffer = {address * 32, bufferWidth, kColour32};
    std::vector<unsigned char> pixels(static_cast<std::size_t>(width) * static_cast<std::size_t>(height) * 4);
    unsigned char* to = pixels.data();
    for (int y = 0; y < height; y++) {
        for (int x = 0; x < width; x++, to += 4) {
            const std::uint32_t colour = ReadPixel(buffer, x, y);
            to[0] = static_cast<unsigned char>(colour);
            to[1] = static_cast<unsigned char>(colour >> 8);
            to[2] = static_cast<unsigned char>(colour >> 16);
            to[3] = 0xFF;
        }
    }
    ShowScreen(pixels.data(), width, height);
}

void ResetGraphics() {
    ClearVideoMemory();
    std::memset(registers, 0, sizeof(registers));
    std::memset(palette, 0, sizeof(palette));
    registers[kPrModeCont] = 1;
    vertexCount = 0;
    imageWidth = 0;
    ResetPackets();
}

} // namespace Ps2Host
