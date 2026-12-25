// The shaders of the renderer for graphics cards. They come after pixel.h, and in front of both are the definitions that
// it needs.

using namespace metal;

struct Settings {
    Scale scale;
    uint width, height; // of what is drawn into
    int left, top;      // where to start in what is read
};

struct Corner {
    float4 position [[position]];
    uint shape [[flat]];
};

// Every shape has 6 corners: a rectangle is two triangles, and a triangle has one that is empty.
vertex Corner PlaceCorner(uint number [[vertex_id]], constant Settings& settings [[buffer(0)]],
                          const device Shape* shapes [[buffer(1)]]) {
    const device Shape& shape = shapes[number / 6];
    const uint corner = number % 6;
    float2 place;
    if ((shape.flags & (SHAPE_SPRITE | SHAPE_TESTS_EDGES)) != 0) {
        const uint i = corner > 2 ? corner - 2 : corner;
        place = float2((i & 1) != 0 ? shape.right : shape.left, i > 1 ? shape.bottom : shape.top);
    } else {
        // The console draws a pixel if its top left corner is inside, and a graphics card if its middle is.
        const uint i = corner > 2 ? 0 : corner;
        place = float2(shape.x[i] * int(settings.scale.across), shape.y[i] * int(settings.scale.down)) /
                    float(16 * SCALE_ONE) + 0.5f;
    }
    Corner result;
    result.position = float4(place.x / float(settings.width) * 2 - 1, 1 - place.y / float(settings.height) * 2, 0, 1);
    result.shape = number / 6;
    return result;
}

// One triangle that covers everything.
vertex float4 CoverAll(uint number [[vertex_id]]) {
    return float4(number == 1 ? 3 : -1, number == 2 ? 3 : -1, 0, 1);
}

static uint PackColour(uint4 parts) {
    return parts.x | parts.y << 8 | parts.z << 16 | parts.w << 24;
}

static uint4 UnpackColour(uint colour) {
    return uint4(colour, colour >> 8, colour >> 16, colour >> 24) & 0xFF;
}

// How many of the renderer's pixels there are for a number of the console's.
static int ScaleSize(int size, uint scale) {
    return (size * int(scale) + SCALE_ONE - 1) / SCALE_ONE;
}

// The same as Wrap for a picture that has more pixels, of which all repeat.
static int WrapScaled(int place, int first, int second, bool clamps, uint scale) {
    if (clamps) {
        return Wrap(place, ScaleSize(first, scale), ScaleSize(second + 1, scale) - 1, true);
    }
    const int size = ScaleSize(first + 1, scale), left = place % size;
    return left < 0 ? left + size : left;
}

struct CardTexels {
    const device uint* texels;
    texture2d<uint, access::read> picture;
    Scale scale;

    uint Read(PIXEL_SHAPE shape, int u, int v) const {
        const bool clampsU = (shape.flags & SHAPE_CLAMP_U) != 0, clampsV = (shape.flags & SHAPE_CLAMP_V) != 0;
        if (shape.isPicture != 0) {
            u = WrapScaled(u, shape.wrapU[0], shape.wrapU[1], clampsU, scale.across);
            v = WrapScaled(v, shape.wrapV[0], shape.wrapV[1], clampsV, scale.down);
            const uint2 size = uint2(picture.get_width(), picture.get_height());
            const uint4 parts = picture.read(min(uint2(uint(u), uint(v)), size - 1));
            return shape.indexMask != 0 ? texels[shape.texels + (parts.w >> shape.indexShift & shape.indexMask)]
                                        : PackColour(parts);
        }
        u = Wrap(u, shape.wrapU[0], shape.wrapU[1], clampsU) - shape.texelsLeft;
        v = Wrap(v, shape.wrapV[0], shape.wrapV[1], clampsV) - shape.texelsTop;
        u = clamp(u, 0, shape.texelsWidth - 1);
        v = clamp(v, 0, shape.texelsHeight - 1);
        return texels[shape.texels + uint(v * shape.texelsWidth + u)];
    }

    // In a picture that was drawn with more pixels, the place is scaled around the middle of one of the console's pixels.
    // When a shape is as large as its texture, it's the place that its own pixels have, so that a copy stays the same.
    float Enlarge(uint isPicture, float place, uint size, float part, bool isSmooth) const {
        if (isPicture == 0 || size == SCALE_ONE) {
            return place;
        }
        return (place - (isSmooth ? 0.5f : part)) * (float(size) / SCALE_ONE) + 0.5f;
    }
    float PlaceAcross(PIXEL_SHAPE shape, float u, bool isSmooth) const {
        return Enlarge(shape.isPicture, u, scale.across, shape.pictureAcross, isSmooth);
    }
    float PlaceDown(PIXEL_SHAPE shape, float v, bool isSmooth) const {
        return Enlarge(shape.isPicture, v, scale.down, shape.pictureDown, isSmooth);
    }
};

static Pixel DrawOne(Corner in, constant Settings& settings, const device Shape* shapes, const device uint* texels,
                     texture2d<uint, access::read> picture, Pixel before) {
    const device Shape& shape = shapes[in.shape];
    const int x = int(in.position.x), y = int(in.position.y);
    if (x < shape.left || x >= shape.right || y < shape.top || y >= shape.bottom) {
        return before;
    }
    if ((shape.flags & SHAPE_TESTS_EDGES) != 0 && !IsInside(shape, settings.scale, x, y)) {
        return before;
    }
    return DrawPixel(shape, settings.scale, CardTexels{texels, picture, settings.scale}, x, y, before);
}

// The card gives what is in the picture already, once every shape before this one is done with the pixel.
struct Both {
    uint4 colour [[color(0)]];
    uint depth [[color(1)]];
};

fragment Both DrawWithDepth(Corner in [[stage_in]], constant Settings& settings [[buffer(0)]],
                            const device Shape* shapes [[buffer(1)]], const device uint* texels [[buffer(2)]],
                            texture2d<uint, access::read> picture [[texture(0)]], Both before) {
    const Pixel after = DrawOne(in, settings, shapes, texels, picture, Pixel{PackColour(before.colour), before.depth});
    return Both{UnpackColour(after.colour), after.depth};
}

fragment uint4 DrawColour(Corner in [[stage_in]], constant Settings& settings [[buffer(0)]],
                          const device Shape* shapes [[buffer(1)]], const device uint* texels [[buffer(2)]],
                          texture2d<uint, access::read> picture [[texture(0)]], uint4 before [[color(0)]]) {
    return UnpackColour(DrawOne(in, settings, shapes, texels, picture, Pixel{PackColour(before), 0}).colour);
}

// Copies a rectangle of the console's pixels as it is.
static uint LoadOne(Corner in, constant Settings& settings, const device Shape* shapes, const device uint* texels) {
    const device Shape& shape = shapes[in.shape];
    const int x = int(in.position.x) * SCALE_ONE / int(settings.scale.across) - shape.texelsLeft;
    const int y = int(in.position.y) * SCALE_ONE / int(settings.scale.down) - shape.texelsTop;
    return texels[shape.texels + uint(y * shape.texelsWidth + x)];
}

fragment uint4 LoadColour(Corner in [[stage_in]], constant Settings& settings [[buffer(0)]],
                          const device Shape* shapes [[buffer(1)]], const device uint* texels [[buffer(2)]]) {
    return UnpackColour(LoadOne(in, settings, shapes, texels));
}

fragment uint LoadDepth(Corner in [[stage_in]], constant Settings& settings [[buffer(0)]],
                        const device Shape* shapes [[buffer(1)]], const device uint* texels [[buffer(2)]]) {
    return LoadOne(in, settings, shapes, texels);
}

// The renderer's pixel that is at the top left corner of one of the console's.
static uint2 FindSample(float4 position, constant Settings& settings) {
    const uint2 place = uint2(position.xy);
    return (place * uint2(settings.scale.across, settings.scale.down) + SCALE_ONE - 1) / SCALE_ONE;
}

fragment uint SaveColour(float4 position [[position]], constant Settings& settings [[buffer(0)]],
                         texture2d<uint, access::read> picture [[texture(0)]]) {
    return PackColour(picture.read(FindSample(position, settings)));
}

fragment uint SaveDepth(float4 position [[position]], constant Settings& settings [[buffer(0)]],
                        texture2d<uint, access::read> picture [[texture(0)]]) {
    return picture.read(FindSample(position, settings)).x;
}

fragment float4 ShowPicture(float4 position [[position]], constant Settings& settings [[buffer(0)]],
                            texture2d<uint, access::read> picture [[texture(0)]]) {
    const uint2 place = uint2(position.xy) + uint2(int2(settings.left, settings.top));
    return float4(float3(picture.read(place).xyz) / 255, 1);
}
