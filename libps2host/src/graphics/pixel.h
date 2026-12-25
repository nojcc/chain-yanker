// What becomes of one pixel that a shape covers. Every renderer compiles this file, so that they all get the same
// result: the processor's as C++, and a graphics card's as part of its shaders, which don't have everything that C++
// has. Whoever includes it defines:
//
//   PIXEL_CODE   what goes in front of a function
//   PIXEL_SHAPE  the type of a reference to a shape
//
// and the types uint and wide, which is an int of 64 bits. The arithmetic has to follow IEEE 754, without shortcuts.
#ifndef PS2HOST_GRAPHICS_PIXEL_H
#define PS2HOST_GRAPHICS_PIXEL_H

// The console's pixels are drawn as this many twelfths of a pixel each.
struct Scale {
    uint across, down;
};
#define SCALE_ONE 12

#define SHAPE_SPRITE 0x1u
#define SHAPE_TEXTURED 0x2u
#define SHAPE_PERSPECTIVE 0x4u // S and T have to be divided by Q
#define SHAPE_SMOOTH_NEAR 0x8u // whether to smooth a texture that looks larger than it is, or smaller
#define SHAPE_SMOOTH_FAR 0x10u
#define SHAPE_CLAMP_U 0x20u // pixels at the ends go on, instead of the texture repeating
#define SHAPE_CLAMP_V 0x40u
#define SHAPE_DECAL 0x80u // the texture as it is, instead of multiplied by the colour
#define SHAPE_TEXTURE_ALPHA 0x100u
#define SHAPE_BLENDS 0x200u
#define SHAPE_BLENDS_MARKED 0x400u // only colours whose opacity has the highest bit
#define SHAPE_CLAMPS_COLOURS 0x800u
#define SHAPE_KEEPS_DEPTH 0x1000u
#define SHAPE_SHADED 0x2000u // the colour changes evenly from corner to corner
#define SHAPE_FOGGED 0x4000u
#define SHAPE_COLOUR_16 0x8000u // the picture has 16 bits a pixel
#define SHAPE_COLOUR_24 0x10000u
#define SHAPE_OPAQUE 0x20000u      // the highest bit of the opacity is always set
#define SHAPE_TESTS_EDGES 0x40000u // for a graphics card: a triangle that it can't be left to find the pixels of

// A shape, with what it's drawn with. Every member has 4 bytes, so that it's the same in every language.
struct Shape {
    // The corners, in sixteenths of the console's pixels from the top left of the picture. A sprite has two.
    int x[3], y[3];
    // What the area to draw in leaves of it, in pixels of the renderer.
    int left, top, right, bottom;
    // The depth, and the place in the texture in its pixels: at the first corner, and how much more there is for each
    // sixteenth of a pixel to the right and down.
    uint z;
    float zAcross, zDown;
    float s, sAcross, sDown;
    float t, tAcross, tDown;
    float q, qAcross, qDown;
    float nearFrom; // the lowest Q at which a texture counts as larger than it is
    uint flags;
    // The colour, and how much of it fog leaves, from 0 to 0xFF. If they change they're the first corner's, and the
    // rest is how much more there is of each part to the right and down, with the fog as the fifth.
    uint colour, fog;
    float partsAcross[5], partsDown[5];
    uint fogColour;
    uint test, alpha, fixedAlpha; // the registers TEST and ALPHA, whose number is by itself
    uint mask;                    // bits of the picture that stay as they are
    uint mostDepth;               // that the depth buffer can hold
    uint widthLog, heightLog;     // the size of the texture
    // Places in the texture: the first and the last one if the ends go on. Otherwise the bits that count, and bits that
    // are always set.
    int wrapU[2], wrapV[2];
    // For a graphics card, which has textures as rows of 32-bit pixels: where the one at the top left is, and the part
    // of the texture that is there.
    uint texels;
    int texelsLeft, texelsTop, texelsWidth, texelsHeight;
    // For a texture that was drawn, and so has the renderer's own pixels: 1, and the part of a pixel that is added to
    // places in it. Some bits of its opacity can be the numbers of a palette, which is where the texels are.
    uint isPicture;
    float pictureAcross, pictureDown;
    uint indexShift, indexMask;
};

struct Pixel {
    uint colour, depth;
};

// Whether the top left of a pixel is on the inner side of the line from one corner of a triangle to another. Triangles
// that share an edge don't both draw the pixels on it. They belong to the one below or to the right.
PIXEL_CODE bool IsInside(PIXEL_SHAPE shape, Scale scale, int from, int to, int x, int y) {
    const int width = shape.x[to] - shape.x[from], height = shape.y[to] - shape.y[from];
    const wide across = wide(x * (16 * SCALE_ONE) - shape.x[from] * int(scale.across)) * int(scale.down);
    const wide down = wide(y * (16 * SCALE_ONE) - shape.y[from] * int(scale.down)) * int(scale.across);
    const wide side = width * down - height * across;
    const bool isTopOrLeft = height < 0 || (height == 0 && width > 0);
    return isTopOrLeft ? side >= 0 : side > 0;
}

PIXEL_CODE bool IsInside(PIXEL_SHAPE shape, Scale scale, int x, int y) {
    return IsInside(shape, scale, 1, 2, x, y) && IsInside(shape, scale, 2, 0, x, y) &&
           IsInside(shape, scale, 0, 1, x, y);
}

PIXEL_CODE uint Part(uint colour, uint index) {
    return colour >> (index * 8) & 0xFFu;
}

// The place in a texture that one outside of it stands for.
PIXEL_CODE int Wrap(int place, int first, int second, bool clamps) {
    if (clamps) {
        return place < first ? first : place > second ? second : place;
    }
    return (place & first) | second;
}

// The place in the texture is in sixteenths of a pixel. A smooth texture mixes the four pixels whose middles are
// nearest.
template <typename Texels> PIXEL_CODE uint ReadTexture(Texels texels, PIXEL_SHAPE shape, int u, int v, bool isSmooth) {
    if (!isSmooth) {
        return texels.Read(shape, u >> 4, v >> 4);
    }
    u -= 8;
    v -= 8;
    const uint right = uint(u & 15), below = uint(v & 15);
    u >>= 4;
    v >>= 4;
    const uint topLeft = texels.Read(shape, u, v), topRight = texels.Read(shape, u + 1, v);
    const uint bottomLeft = texels.Read(shape, u, v + 1), bottomRight = texels.Read(shape, u + 1, v + 1);
    uint result = 0;
    for (uint i = 0; i < 4; i++) {
        const uint upper = Part(topLeft, i) * (16 - right) + Part(topRight, i) * right;
        const uint lower = Part(bottomLeft, i) * (16 - right) + Part(bottomRight, i) * right;
        result |= (upper * (16 - below) + lower * below) >> 8 << (i * 8);
    }
    return result;
}

// One of the parts that change evenly, at a place from the first corner on.
PIXEL_CODE uint ChangedPart(PIXEL_SHAPE shape, uint index, uint first, float across, float down) {
    // Rounded numbers can add up to a little less than a whole one.
    const float little = 0.015625f;
    const float value =
        floor(float(first) + across * shape.partsAcross[index] + down * shape.partsDown[index] + little);
    return value < 0 ? 0u : value > 255.0f ? 0xFFu : uint(value);
}

// Fog leaves this much of a colour and puts its own in place of the rest. The opacity stays as it is.
PIXEL_CODE uint AddFog(uint colour, uint kept, uint fogColour) {
    if (kept == 0xFFu) {
        return colour;
    }
    uint result = colour & 0xFF000000u;
    for (uint i = 0; i < 3; i++) {
        result |= ((Part(colour, i) * kept >> 8) + (Part(fogColour, i) * (0xFFu - kept) >> 8)) << (i * 8);
    }
    return result;
}

// 0x80 times a colour leaves it as it is.
PIXEL_CODE uint Modulate(uint texel, uint colour) {
    uint result = 0;
    for (uint i = 0; i < 4; i++) {
        const uint value = Part(texel, i) * Part(colour, i) >> 7;
        result |= (value > 0xFFu ? 0xFFu : value) << (i * 8);
    }
    return result;
}

PIXEL_CODE bool PassesAlphaTest(uint test, uint alpha) {
    const uint reference = test >> 4 & 0xFFu;
    switch (test >> 1 & 7u) {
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

// Mixes a colour with the one in the picture: (A - B) * C / 0x80 + D. ALPHA says what each of them is. A and B can be
// the new colour, the old one or 0, and so can D. C is the opacity of either colour, or a number in the register. The
// opacity itself isn't mixed.
PIXEL_CODE uint Blend(PIXEL_SHAPE shape, uint colour, uint before) {
    const uint a = shape.alpha & 3u, b = shape.alpha >> 2 & 3u, c = shape.alpha >> 4 & 3u, d = shape.alpha >> 6 & 3u;
    const uint colourA = a == 0 ? colour : a == 1 ? before : 0;
    const uint colourB = b == 0 ? colour : b == 1 ? before : 0;
    const uint colourD = d == 0 ? colour : d == 1 ? before : 0;
    const int opacity = int(c == 0 ? colour >> 24 : c == 1 ? before >> 24 : shape.fixedAlpha);
    const bool clamps = (shape.flags & SHAPE_CLAMPS_COLOURS) != 0;
    uint result = colour & 0xFF000000u;
    for (uint i = 0; i < 3; i++) {
        const int value = ((int(Part(colourA, i)) - int(Part(colourB, i))) * opacity >> 7) + int(Part(colourD, i));
        result |= (clamps ? uint(value < 0 ? 0 : value > 0xFF ? 0xFF : value) : uint(value) & 0xFFu) << (i * 8);
    }
    return result;
}

// Draws one pixel, over what is there. The place is in the renderer's pixels. The type Texels has a function that
// reads one pixel of the shape's texture, whose place can be outside:
//
//   uint Read(PIXEL_SHAPE shape, int u, int v)
//
// and two that turn a place in the texture into one in what Read reads, which can have more pixels:
//
//   float PlaceAcross(PIXEL_SHAPE shape, float u, bool isSmooth)
//   float PlaceDown(PIXEL_SHAPE shape, float v, bool isSmooth)
template <typename Texels>
PIXEL_CODE Pixel DrawPixel(PIXEL_SHAPE shape, Scale scale, Texels texels, int x, int y, Pixel before) {
    // From the first corner, in sixteenths of the console's pixels.
    const float across = float(x * (16 * SCALE_ONE) - shape.x[0] * int(scale.across)) / float(scale.across);
    const float down = float(y * (16 * SCALE_ONE) - shape.y[0] * int(scale.down)) / float(scale.down);

    uint colour = shape.colour;
    if ((shape.flags & SHAPE_SHADED) != 0) {
        colour = 0;
        for (uint i = 0; i < 4; i++) {
            colour |= ChangedPart(shape, i, Part(shape.colour, i), across, down) << (i * 8);
        }
    }
    if ((shape.flags & SHAPE_TEXTURED) != 0) {
        float u = shape.s + across * shape.sAcross + down * shape.sDown;
        float v = shape.t + across * shape.tAcross + down * shape.tDown;
        bool isSmooth = (shape.flags & SHAPE_SMOOTH_NEAR) != 0;
        if ((shape.flags & SHAPE_PERSPECTIVE) != 0) {
            const float q = shape.q + across * shape.qAcross + down * shape.qDown;
            u = u / q;
            v = v / q;
            if ((q < 0 ? -q : q) < shape.nearFrom) {
                isSmooth = (shape.flags & SHAPE_SMOOTH_FAR) != 0;
            }
        }
        // Not a place that a program could mean, or no number at all.
        const float limit = 1048576.0f;
        if (!(u > -limit && u < limit && v > -limit && v < limit)) {
            return before;
        }
        u = texels.PlaceAcross(shape, u, isSmooth);
        v = texels.PlaceDown(shape, v, isSmooth);
        const uint texel = ReadTexture(texels, shape, int(floor(u * 16.0f)), int(floor(v * 16.0f)), isSmooth);
        const uint opacity = colour & 0xFF000000u;
        colour = (shape.flags & SHAPE_DECAL) != 0 ? texel : Modulate(texel, colour);
        if ((shape.flags & SHAPE_TEXTURE_ALPHA) == 0) {
            colour = (colour & 0xFFFFFFu) | opacity;
        }
    }
    if ((shape.flags & SHAPE_FOGGED) != 0) {
        colour = AddFog(colour, ChangedPart(shape, 4, shape.fog, across, down), shape.fogColour);
    }

    uint mask = shape.mask;
    bool writesColour = true;
    bool writesDepth = (shape.flags & SHAPE_KEEPS_DEPTH) == 0;
    if ((shape.test & 1u) != 0 && !PassesAlphaTest(shape.test, colour >> 24)) {
        const uint failure = shape.test >> 12 & 3u;
        writesColour = failure == 1 || failure == 3;
        writesDepth = writesDepth && failure == 2;
        mask |= failure == 3 ? 0xFF000000u : 0u;
    }

    uint z = shape.z;
    if (shape.zAcross != 0 || shape.zDown != 0) {
        const float limit = 4294967040.0f; // the last number before 2^32
        float more = floor(across * shape.zAcross + down * shape.zDown);
        more = more < -limit ? -limit : more > limit ? limit : more;
        if (more < 0) {
            const uint less = uint(-more);
            z = less > z ? 0u : z - less;
        } else {
            const uint sum = z + uint(more);
            z = sum < z ? 0xFFFFFFFFu : sum;
        }
    }
    z = z > shape.mostDepth ? shape.mostDepth : z;
    // The test of the opacity in the picture is for its highest bit. 24-bit pictures have none.
    if ((shape.test >> 14 & 1u) != 0 && (shape.flags & SHAPE_COLOUR_24) == 0 &&
        before.colour >> 31 != (shape.test >> 15 & 1u)) {
        return before;
    }
    const uint depthTest = shape.test >> 17 & 3u;
    if (depthTest == 0 || (depthTest == 2 && z < before.depth) || (depthTest == 3 && z <= before.depth)) {
        return before;
    }

    Pixel after = before;
    if (writesColour) {
        if ((shape.flags & SHAPE_BLENDS) != 0 &&
            ((shape.flags & SHAPE_BLENDS_MARKED) == 0 || (colour & 0x80000000u) != 0)) {
            colour = Blend(shape, colour, before.colour);
        }
        if ((shape.flags & SHAPE_OPAQUE) != 0) {
            colour |= 0x80000000u;
        }
        after.colour = (colour & ~mask) | (before.colour & mask);
        // Only what the picture can hold.
        if ((shape.flags & SHAPE_COLOUR_16) != 0) {
            after.colour &= 0x80F8F8F8u;
        } else if ((shape.flags & SHAPE_COLOUR_24) != 0) {
            after.colour = (after.colour & 0xFFFFFFu) | 0x80000000u;
        }
    }
    if (writesDepth) {
        after.depth = z;
    }
    return after;
}

#endif
