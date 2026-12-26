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

// What is done to every corner of a mesh.
struct Placing {
    float4x4 matrix;
    float4 tint; // the corners' colours are multiplied by it
    float2 move; // in the texture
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

vertex Inside PlaceMeshCorner(Corner corner [[stage_in]], constant Picture& picture [[buffer(0)]],
                              constant Placing& placing [[buffer(1)]]) {
    // The same, but the last part is the distance, which the card divides the others by.
    const float4 place = placing.matrix * float4(corner.place, 1);
    const float x = place.x * picture.resolution + (picture.side + 0.5f) * place.w;
    const float y = place.y * picture.resolution + 0.5f * place.w;
    Inside result;
    result.position = float4(x / picture.width * 2 - place.w, place.w - y / picture.height * 2, place.z, place.w);
    result.texturePlace = corner.texturePlace + placing.move;
    result.colour = saturate(corner.colour * placing.tint);
    return result;
}

struct Look {
    uint blend, opacityTest, opacity, isSmooth;
    float fogStart, fogEnd;
    float fogRed, fogGreen, fogBlue;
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

static Colour FindMeshColour(Inside in, constant Look& look, texture2d<float> texture, sampler how) {
    // The last part of a pixel's position is 1 divided by its distance.
    return AddFog(FindColour(in, look, texture, how), Colour{look.fogRed, look.fogGreen, look.fogBlue, 0},
                  ClearShare(1 / in.position.w, look.fogStart, look.fogEnd));
}

// The card adds this to what is in the picture, or takes it away. The last part is how much of the picture goes before
// that.
static float4 Weigh(uint blend, Colour colour) {
    const float share = ShareOf(blend, colour);
    return float4(float3(colour.red, colour.green, colour.blue) * share,
                  blend == BLEND_REPLACE || blend == BLEND_MIX ? share : 0.0f);
}

fragment float4 Draw(Inside in [[stage_in]], constant Look& look [[buffer(0)]], texture2d<float> texture [[texture(0)]],
                     sampler how [[sampler(0)]]) {
    return Weigh(look.blend, FindColour(in, look, texture, how));
}

fragment float4 DrawMesh(Inside in [[stage_in]], constant Look& look [[buffer(0)]],
                         texture2d<float> texture [[texture(0)]], sampler how [[sampler(0)]]) {
    return Weigh(look.blend, FindMeshColour(in, look, texture, how));
}

// To make the picture brighter, the card multiplies this by what is there before it adds it.
fragment float4 Brighten(Inside in [[stage_in]], constant Look& look [[buffer(0)]],
                         texture2d<float> texture [[texture(0)]], sampler how [[sampler(0)]]) {
    return float4(ShareOf(look.blend, FindColour(in, look, texture, how)));
}

// The same as all of these where the opacity can be above full, and the blends that a card can't mix by itself. The
// shader gets what is in the picture, once everything before this is done with the pixel.
static float4 MixStrong(uint blend, Colour colour, float4 before) {
    const Colour after = DrawOver(blend, colour, Colour{before.x, before.y, before.z, before.w});
    return float4(after.red, after.green, after.blue, after.opacity);
}

fragment float4 DrawStrong(Inside in [[stage_in]], constant Look& look [[buffer(0)]],
                           texture2d<float> texture [[texture(0)]], sampler how [[sampler(0)]],
                           float4 before [[color(0)]]) {
    return MixStrong(look.blend, FindColour(in, look, texture, how), before);
}

fragment float4 DrawMeshStrong(Inside in [[stage_in]], constant Look& look [[buffer(0)]],
                               texture2d<float> texture [[texture(0)]], sampler how [[sampler(0)]],
                               float4 before [[color(0)]]) {
    return MixStrong(look.blend, FindMeshColour(in, look, texture, how), before);
}
