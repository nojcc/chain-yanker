#include "ps2host/drawing.h"

#include <algorithm>
#include <unordered_map>

#include <SDL3/SDL_log.h>

#include "drawing/renderer.h"

namespace Ps2Host {
namespace Rendering {
namespace {

std::unique_ptr<Renderer> renderer;
std::unordered_map<int, uint> textures; // the highest opacity in each one
int lastTexture;
bool hasPicture; // that was started, and not shown yet

uint OpacityOf(uint colour) {
    return colour >> 24;
}

} // namespace

Renderer& GetRenderer() {
    if (!renderer) {
        renderer = MakeProcessorRenderer({1, 4, 3});
    }
    return *renderer;
}

void SetRenderer(std::unique_ptr<Renderer> newRenderer) {
    renderer = std::move(newRenderer);
    textures.clear();
    hasPicture = false;
}

Size FindSize(const View& view, int width, int height) {
    // How much wider than 4 by 3 it is says how many places there are. Both sides have the same whole number of pixels,
    // so that the middle is the same as in a picture without them.
    const int across = width * view.resolution;
    const int more = across * (view.aspectWidth * 3 - view.aspectHeight * 4);
    const int side = (more + view.aspectHeight * 4) / (view.aspectHeight * 8);
    return {across + side * 2, height * view.resolution, side, view.resolution};
}

} // namespace Rendering

using namespace Rendering;

int MakeTexture(const void* colours, int width, int height) {
    if (width < 1 || height < 1) {
        SDL_LogError(SDL_LOG_CATEGORY_RENDER, "A texture can't have %d by %d pixels", width, height);
        return 0;
    }
    const uint* const first = static_cast<const uint*>(colours);
    if (!GetRenderer().MakeTexture(lastTexture + 1, first, width, height)) {
        return 0;
    }
    uint highest = 0;
    for (std::size_t i = 0; i < static_cast<std::size_t>(width) * static_cast<std::size_t>(height); i++) {
        highest = std::max(highest, OpacityOf(first[i]));
    }
    lastTexture++;
    textures[lastTexture] = highest;
    return lastTexture;
}

void FreeTexture(int texture) {
    if (textures.erase(texture) != 0) {
        GetRenderer().FreeTexture(texture);
    }
}

void StartPicture(int width, int height, unsigned int colour) {
    GetRenderer().Start(FindSize(GetRenderer().view, width, height), colour);
    hasPicture = true;
}

void DrawShape(const Corner* corners, int count, const Style& style) {
    uint textureOpacity = 0x80;
    if (style.texture != 0) {
        const auto found = textures.find(style.texture);
        if (found == textures.end()) {
            SDL_LogError(SDL_LOG_CATEGORY_RENDER, "There is no texture %d to draw with", style.texture);
            return;
        }
        textureOpacity = found->second;
    }
    if (!hasPicture || count < 3 || style.opacityTest == OpacityTest::kNever) {
        return;
    }
    uint highest = 0;
    for (int i = 0; i < count; i++) {
        highest = std::max(highest, OpacityOf(corners[i].colour));
    }
    GetRenderer().Draw({corners, count, style, style.blend == Blend::kMix && highest * textureOpacity > 0x80 * 0x80});
}

void ShowPicture() {
    if (hasPicture) {
        hasPicture = false;
        GetRenderer().Show();
    }
}

} // namespace Ps2Host
