// The game copies a texture to the PS2's video memory whenever it draws with it, so it can change one or load another
// one to the same place at any time. Here a texture belongs to what's in memory, not to its place, and stays for as
// long as the game keeps drawing with it.
#include "bindings/drawing.h"

#include <algorithm>
#include <bit>
#include <functional>
#include <map>
#include <string>
#include <string_view>
#include <tuple>
#include <unordered_map>
#include <vector>

#include <SDL3/SDL_log.h>

#include "bindings/system.h"
#include "copy/contents.h"
#include "ps2host/drawing.h"
#include "ps2host/memory.h"

namespace {

// How many pictures a texture stays for that isn't in them.
constexpr int kKeptPictures = 10;

// The hashes of the pixels and of the palette, the width, the height, the bits of a pixel and how many pages there are
// next to each other.
using Contents = std::tuple<size_t, size_t, int, int, int, int>;

struct Texture {
    int number;
    int lastPicture; // that it was in
};

std::map<Contents, Texture> textures;
std::unordered_map<const void*, int> found; // in this picture, by their places in memory
int picture;

} // namespace

static size_t HashOf(const void* data, size_t size) {
    return std::hash<std::string_view>()({static_cast<const char*>(data), size});
}

// Returns the texture with these contents. If there's none, `unpack` gives its colours.
template <typename Unpack> static int FindContents(const Contents& contents, Unpack unpack) {
    const auto [entry, isNew] = textures.try_emplace(contents);
    if (isNew) {
        entry->second.number = Ps2Host::MakeTexture(unpack(), std::get<2>(contents), std::get<3>(contents));
    }
    entry->second.lastPicture = picture;
    return entry->second.number;
}

// Unpacks a texture to an image of this size, with nothing to the right of it and below it.
static std::vector<uint32_t> UnpackTo(const Files::Texture& texture, int width, int height) {
    std::vector<uint32_t> colors = Files::UnpackTexture(texture);
    if (width == texture.width && height == texture.height) {
        return colors;
    }
    std::vector<uint32_t> whole(static_cast<size_t>(width) * static_cast<size_t>(height));
    for (int y = 0; y < texture.height; y++) {
        std::copy_n(colors.begin() + static_cast<ptrdiff_t>(y) * texture.width, texture.width,
                    whole.begin() + static_cast<ptrdiff_t>(y) * width);
    }
    return whole;
}

static int FindFile(const void* file) {
    // The game doesn't say how large a file is, only where it starts.
    const unsigned int address = Ps2Host::AddressOf(file);
    const size_t room = address < PS2_MAIN_SIZE ? PS2_MAIN_SIZE - address : 0;
    Files::Texture texture;
    std::string error;
    if (!Files::ReadTexture({static_cast<const unsigned char*>(file), room}, &texture, &error)) {
        static bool isLogged;
        if (!isLogged) {
            isLogged = true;
            SDL_LogWarn(SDL_LOG_CATEGORY_APPLICATION, "Something is drawn without its texture: %s", error.c_str());
        }
        return 0;
    }
    // The PS2's textures have a power of two in both directions, and the game's places in a texture are parts of that.
    const int width = static_cast<int>(std::bit_ceil(static_cast<unsigned>(texture.width)));
    const int height = static_cast<int>(std::bit_ceil(static_cast<unsigned>(texture.height)));
    std::vector<uint32_t> colors;
    return FindContents({HashOf(texture.pixels.data(), texture.pixels.size()),
                         HashOf(texture.palette.data(), texture.palette.size()), width, height, texture.bits,
                         texture.pagesAcross},
                        [&] {
                            colors = UnpackTo(texture, width, height);
                            return colors.data();
                        });
}

int Draw_FindTexture(const void* file) {
    const auto [entry, isNew] = found.try_emplace(file);
    if (isNew) {
        entry->second = FindFile(file);
    }
    return entry->second;
}

int Draw_FindPicture(const void* colors, int width, int height) {
    const auto [entry, isNew] = found.try_emplace(colors);
    if (isNew) {
        const size_t size = static_cast<size_t>(width) * static_cast<size_t>(height) * 4;
        entry->second = FindContents({HashOf(colors, size), 0, width, height, 32, 0}, [&] { return colors; });
    }
    return entry->second;
}

void Draw_FreeTextures(void) {
    for (const auto& [contents, texture] : textures) {
        Ps2Host::FreeTexture(texture.number);
    }
    textures.clear();
    found.clear();
}

void Draw_StartPicture(int width, int height, unsigned int color) {
    picture++;
    found.clear();
    std::erase_if(textures, [](const auto& entry) {
        const Texture& texture = entry.second;
        const bool isOld = picture - texture.lastPicture > kKeptPictures;
        if (isOld) {
            Ps2Host::FreeTexture(texture.number);
        }
        return isOld;
    });
    Ps2Host::StartPicture(width, height, color);
}

void Draw_Shape(const DrawCorner* corners, int count, const DrawStyle* style) {
    static_assert(static_cast<int>(Ps2Host::Blend::kMix) == DRAW_MIX);
    static_assert(static_cast<int>(Ps2Host::Blend::kAdd) == DRAW_ADD);
    static_assert(static_cast<int>(Ps2Host::Blend::kTakeAway) == DRAW_TAKE_AWAY);
    static_assert(static_cast<int>(Ps2Host::OpacityTest::kAll) == DRAW_ANY_OPACITY);
    if (style->depthTest < DRAW_ANY_DEPTH) {
        return; // no pixel passes it
    }
    std::vector<Ps2Host::Corner> converted;
    for (const DrawCorner* corner = corners; corner != corners + count; corner++) {
        converted.push_back({corner->x, corner->y, corner->depth, corner->u, corner->v, corner->color});
    }
    Ps2Host::Style result;
    result.texture = style->texture;
    result.isSmooth = style->isSmooth != 0;
    result.repeatsAcross = style->repeatsAcross != 0;
    result.repeatsDown = style->repeatsDown != 0;
    result.blend = static_cast<Ps2Host::Blend>(style->blend);
    result.opacityTest = static_cast<Ps2Host::OpacityTest>(style->opacityTest);
    result.opacity = style->opacity;
    result.depthTest = static_cast<Ps2Host::DepthTest>(style->depthTest - DRAW_ANY_DEPTH);
    result.keepsSides = style->keepsSides != 0;
    Ps2Host::DrawShape(converted.data(), count, result);
}

void Draw_ShowPicture(void) {
    Ps2Host::ShowPicture();
}
