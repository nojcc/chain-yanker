// The shaders of the renderer for graphics cards. They come after pixel.h, and in front of both are the definitions that
// it needs.

using namespace metal;

struct Picture {
    float width, height, side, resolution; // in its pixels, and pixels for each place
};

struct Corner {
    float3 place [[attribute(0)]];
    float2 texturePlace [[attribute(1)]];
    float4 colour [[attribute(2)]];
};

struct Inside {
    float4 position [[position]];
    float2 texturePlace;
    float4 colour;
};

vertex Inside PlaceCorner(Corner corner [[stage_in]], constant Picture& picture [[buffer(0)]]) {
    // A graphics card draws a pixel if its middle is inside, not its top left corner.
    const float x = corner.place.x * picture.resolution + picture.side + 0.5f;
    const float y = corner.place.y * picture.resolution + 0.5f;
    Inside result;
    result.position = float4(x / picture.width * 2 - 1, 1 - y / picture.height * 2, corner.place.z, 1);
    result.texturePlace = corner.texturePlace;
    result.colour = corner.colour;
    return result;
}

struct Look {
    uint blend, opacityTest, opacity, isSmooth;
};

static Colour FindColour(Inside in, constant Look& look, texture2d<float> texture, sampler how) {
    float2 place = in.texturePlace;
    if (look.isSmooth == 0) {
        place += TEXTURE_SHIFT / float2(texture.get_width(), texture.get_height());
    }
    const float4 texel = texture.sample(how, place);
    const Colour colour = Multiply(Colour{texel.x, texel.y, texel.z, texel.w},
                                   Colour{in.colour.x, in.colour.y, in.colour.z, in.colour.w});
    if (!PassesOpacityTest(look.opacityTest, look.opacity, colour.opacity)) {
        discard_fragment();
    }
    return colour;
}

// The card adds this to what is in the picture, or takes it away. The last part is how much of the picture goes before
// that.
fragment float4 Draw(Inside in [[stage_in]], constant Look& look [[buffer(0)]], texture2d<float> texture [[texture(0)]],
                     sampler how [[sampler(0)]]) {
    const Colour colour = FindColour(in, look, texture, how);
    const float share = ShareOf(look.blend, colour);
    return float4(float3(colour.red, colour.green, colour.blue) * share,
                  look.blend == BLEND_REPLACE || look.blend == BLEND_MIX ? share : 0.0f);
}

// The same for shapes whose opacity can be above full, which a card can't mix by itself. The shader gets what is in the
// picture, once every shape before this one is done with the pixel.
fragment float4 DrawStrong(Inside in [[stage_in]], constant Look& look [[buffer(0)]],
                           texture2d<float> texture [[texture(0)]], sampler how [[sampler(0)]],
                           float4 before [[color(0)]]) {
    const Colour after =
        DrawOver(look.blend, FindColour(in, look, texture, how), Colour{before.x, before.y, before.z, before.w});
    return float4(after.red, after.green, after.blue, after.opacity);
}
