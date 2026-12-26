// What becomes of one pixel that a shape covers. Both renderers compile this file, the processor's as C++ and a
// graphics card's as part of its shaders, which don't have everything that C++ has. Whoever includes it defines
// PIXEL_CODE, which goes in front of a function, and the type uint.
#ifndef PS2HOST_DRAWING_PIXEL_H
#define PS2HOST_DRAWING_PIXEL_H

// From 0 to 1, which stands for 0xFF.
struct Colour {
    float red, green, blue, opacity;
};
#define FULL_OPACITY (128.0f / 255.0f)

// How far to the right of and below its place a texture is read if it isn't smooth, in its own pixels. A place between
// two of them that is a little too low because of rounding still gives the right one.
#define TEXTURE_SHIFT (1.0f / 32.0f)

// The numbers of Blend and OpacityTest in ps2host/drawing.h.
#define BLEND_REPLACE 0u
#define BLEND_MIX 1u
#define BLEND_ADD 2u
#define BLEND_TAKE_AWAY 3u
#define BLEND_BRIGHTEN 4u
#define BLEND_CONTRAST 5u
#define BLEND_ADD_BEHIND 6u

PIXEL_CODE float Limit(float part) {
    return part < 0.0f ? 0.0f : part > 1.0f ? 1.0f : part;
}

// A texture's colour times a shape's.
PIXEL_CODE Colour Multiply(Colour texel, Colour colour) {
    const float full = 1.0f / FULL_OPACITY;
    colour.red = Limit(texel.red * colour.red * full);
    colour.green = Limit(texel.green * colour.green * full);
    colour.blue = Limit(texel.blue * colour.blue * full);
    colour.opacity = Limit(texel.opacity * colour.opacity * full);
    return colour;
}

// How much of a mesh's own colour is left at a distance, with fog from one distance to another.
PIXEL_CODE float ClearShare(float distance, float start, float end) {
    return start == end ? 1.0f : Limit((end - distance) / (end - start));
}

PIXEL_CODE Colour AddFog(Colour colour, Colour fog, float clear) {
    colour.red = fog.red + (colour.red - fog.red) * clear;
    colour.green = fog.green + (colour.green - fog.green) * clear;
    colour.blue = fog.blue + (colour.blue - fog.blue) * clear;
    return colour;
}

PIXEL_CODE bool PassesOpacityTest(uint test, uint level, float opacity) {
    // A whole number that rounding made a little too low still counts as that number. A texture's opacity times a
    // shape's is a multiple of 1 / 128.
    const uint value = uint(opacity * 255.0f + 1.0f / 256.0f);
    switch (test) {
    case 0u:
        return false;
    case 1u:
        return true;
    case 2u:
        return value < level;
    case 3u:
        return value <= level;
    case 4u:
        return value == level;
    case 5u:
        return value >= level;
    case 6u:
        return value > level;
    default:
        return value != level;
    }
}

// How much of a shape's colour counts: 1 if its opacity is full, and up to almost 2.
PIXEL_CODE float ShareOf(uint blend, Colour colour) {
    return blend == BLEND_REPLACE ? 1.0f : colour.opacity / FULL_OPACITY;
}

PIXEL_CODE float BlendPart(uint blend, float share, float part, float before) {
    if (blend == BLEND_CONTRAST) {
        return Limit(before + (before - part) * share);
    }
    if (blend == BLEND_ADD_BEHIND) {
        return Limit(part + before * share);
    }
    const float kept = blend == BLEND_REPLACE || blend == BLEND_MIX ? 1.0f - share : 1.0f;
    return Limit(before * kept + (blend == BLEND_TAKE_AWAY ? -part : part) * share);
}

// The picture's colour once a shape's was drawn over it. The picture has no opacity of its own.
PIXEL_CODE Colour DrawOver(uint blend, Colour colour, Colour before) {
    const float share = ShareOf(blend, colour);
    if (blend == BLEND_BRIGHTEN) {
        colour = before; // what's added is a share of what was there
    }
    before.red = BlendPart(blend, share, colour.red, before.red);
    before.green = BlendPart(blend, share, colour.green, before.green);
    before.blue = BlendPart(blend, share, colour.blue, before.blue);
    return before;
}

#endif
