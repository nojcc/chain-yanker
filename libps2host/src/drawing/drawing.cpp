#include "ps2host/drawing.h"

#include <algorithm>
#include <unordered_map>

#include <SDL3/SDL_log.h>

#include "drawing/renderer.h"

namespace Ps2Host {
namespace Rendering {
namespace {

struct Mesh {
    int triangles;
    uint highestOpacity;
    int bones; // how many it needs, or 0 if it doesn't bend
};

std::unique_ptr<Renderer> renderer;
std::unordered_map<int, uint> textures; // the highest opacity in each one
std::unordered_map<int, Mesh> meshes;
int lastTexture, lastMesh;
bool hasPicture; // that was started, and not shown yet

uint OpacityOf(uint colour) {
    return colour >> 24;
}

// Finds the highest opacity that a texture has, or logs that there's no such texture and returns false.
bool FindOpacity(int texture, uint* opacity) {
    *opacity = 0x80;
    if (texture == 0) {
        return true;
    }
    const auto found = textures.find(texture);
    if (found == textures.end()) {
        SDL_LogError(SDL_LOG_CATEGORY_RENDER, "There is no texture %d to draw with", texture);
        return false;
    }
    *opacity = found->second;
    return true;
}

// Whether a graphics card can't mix it by itself: because of the blend, or because an opacity above full makes a
// difference.
bool IsStrong(Blend blend, float colourOpacity, uint textureOpacity) {
    return blend == Blend::kContrast || blend == Blend::kAddBehind ||
           ((blend == Blend::kMix || blend == Blend::kBrighten) &&
            colourOpacity * static_cast<float>(textureOpacity) > 0x80 * 0x80);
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
    meshes.clear();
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
    uint textureOpacity;
    if (!FindOpacity(style.texture, &textureOpacity) || !hasPicture || count < 3 ||
        style.opacityTest == OpacityTest::kNever) {
        return;
    }
    uint highest = 0;
    for (int i = 0; i < count; i++) {
        highest = std::max(highest, OpacityOf(corners[i].colour));
    }
    GetRenderer().Draw({corners, count, style, IsStrong(style.blend, static_cast<float>(highest), textureOpacity)});
}

int MakeMesh(const MeshCorner* corners, int cornerCount, const unsigned int* numbers, int numberCount) {
    return MakeMesh(corners, nullptr, cornerCount, numbers, numberCount);
}

int MakeMesh(const MeshCorner* corners, const MeshBend* bends, int cornerCount, const unsigned int* numbers,
             int numberCount) {
    if (cornerCount < 1 || numberCount < 3 || numberCount % 3 != 0 ||
        std::any_of(
            numbers, numbers + numberCount,
            [&](unsigned int number) { return number >= static_cast<unsigned int>(cornerCount); })) {
        SDL_LogError(SDL_LOG_CATEGORY_RENDER, "A mesh with %d corners can't have triangles from these %d numbers",
                     cornerCount, numberCount);
        return 0;
    }
    int bones = 0;
    for (int i = 0; bends != nullptr && i < cornerCount; i++) {
        bones = std::max(bones, *std::max_element(bends[i].bones, bends[i].bones + 3) + 1);
    }
    if (bones > kMostBones) {
        SDL_LogError(SDL_LOG_CATEGORY_RENDER, "A mesh can't have %d bones, only up to %d", bones, kMostBones);
        return 0;
    }
    if (!GetRenderer().MakeMesh(lastMesh + 1, corners, bends, cornerCount, numbers, numberCount)) {
        return 0;
    }
    uint highest = 0;
    for (int i = 0; i < cornerCount; i++) {
        highest = std::max(highest, OpacityOf(corners[i].colour));
    }
    lastMesh++;
    meshes[lastMesh] = {numberCount / 3, highest, bones};
    return lastMesh;
}

void FreeMesh(int mesh) {
    if (meshes.erase(mesh) != 0) {
        GetRenderer().FreeMesh(mesh);
    }
}

void DrawMesh(int mesh, int first, int count, const MeshStyle& look) {
    const auto found = meshes.find(mesh);
    if (found == meshes.end() || first < 0 || count < 0 || count > found->second.triangles - first) {
        SDL_LogError(SDL_LOG_CATEGORY_RENDER, "There is no mesh %d with triangles from %d to %d", mesh, first,
                     first + count);
        return;
    }
    if (found->second.bones > (look.bones != nullptr ? look.boneCount : 0) || look.boneCount > kMostBones) {
        SDL_LogError(SDL_LOG_CATEGORY_RENDER, "Mesh %d needs %d bones, but gets %d", mesh, found->second.bones,
                     look.boneCount);
        return;
    }
    uint textureOpacity;
    if (!FindOpacity(look.style.texture, &textureOpacity) || !hasPicture || count == 0 ||
        look.style.opacityTest == OpacityTest::kNever) {
        return;
    }
    const float highest = std::min(static_cast<float>(found->second.highestOpacity) * look.tint.opacity, 255.0f);
    GetRenderer().Draw({mesh, first, count, look, IsStrong(look.style.blend, highest, textureOpacity)});
}

void ShowPicture() {
    if (hasPicture) {
        hasPicture = false;
        GetRenderer().Show();
    }
}

} // namespace Ps2Host
