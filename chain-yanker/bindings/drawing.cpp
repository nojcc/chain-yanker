// The game copies a texture to the PS2's video memory whenever it draws with it, so it can change one or load another
// one to the same place at any time. Here a texture belongs to what's in memory, not to its place, and stays for as
// long as the game keeps drawing with it.
#include "bindings/drawing.h"
#include "bindings/pictures.h"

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

using Files::Data;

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

struct Mesh {
    struct Piece {
        int texture;
        int first, count; // of its triangles
    };
    int number;
    std::vector<Piece> pieces;
};

// By their places in memory, and the textures by that of their pack.
std::unordered_map<const void*, Mesh> meshes;
std::unordered_map<const void*, std::vector<int>> packs;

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

// The game doesn't say how large a file is, only where it starts. This is everything from there on.
static Data DataFrom(const void* file) {
    const unsigned int address = Ps2Host::AddressOf(file);
    return {static_cast<const unsigned char*>(file), address < PS2_MAIN_SIZE ? PS2_MAIN_SIZE - address : 0};
}

// The PS2's textures have a power of two in both directions, and the game's places in a texture are parts of that.
static int PowerOfTwo(int size) {
    return static_cast<int>(std::bit_ceil(static_cast<unsigned>(size)));
}

static int FindFile(const void* file) {
    Files::Texture texture;
    std::string error;
    if (!Files::ReadTexture(DataFrom(file), &texture, &error)) {
        static bool isLogged;
        if (!isLogged) {
            isLogged = true;
            SDL_LogWarn(SDL_LOG_CATEGORY_APPLICATION, "Something is drawn without its texture: %s", error.c_str());
        }
        return 0;
    }
    const int width = PowerOfTwo(texture.width), height = PowerOfTwo(texture.height);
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

static const std::vector<int>& FindPack(const void* pack) {
    const auto [entry, isNew] = packs.try_emplace(pack);
    if (isNew && pack != nullptr) {
        std::vector<Files::Texture> files;
        std::string error;
        if (!Files::ReadTexturePack(DataFrom(pack), &files, &error)) {
            SDL_LogWarn(SDL_LOG_CATEGORY_APPLICATION, "Meshes are drawn without their textures: %s", error.c_str());
        }
        for (const Files::Texture& file : files) {
            const int width = PowerOfTwo(file.width), height = PowerOfTwo(file.height);
            entry->second.push_back(Ps2Host::MakeTexture(UnpackTo(file, width, height).data(), width, height));
        }
    }
    return entry->second;
}

static const Mesh& FindMesh(const void* place, const void* pack) {
    const auto [entry, isNew] = meshes.try_emplace(place);
    Mesh& mesh = entry->second;
    if (!isNew) {
        return mesh;
    }
    const Data data = DataFrom(place);
    Files::Model::Mesh file;
    std::string error;
    if (!Files::ReadMesh(data, &file, &error)) {
        SDL_LogWarn(SDL_LOG_CATEGORY_APPLICATION, "A mesh isn't drawn: %s", error.c_str());
        return mesh;
    }
    const std::vector<int>& numbers = FindPack(pack);
    std::vector<Ps2Host::MeshCorner> corners;
    std::vector<Ps2Host::MeshBend> bends;
    std::vector<unsigned int> triangles;
    for (const Files::Model::Piece& piece : file.pieces) {
        const Files::Triangles unpacked = Files::UnpackTriangles(data, piece);
        const size_t texture = static_cast<size_t>(piece.texture);
        const unsigned int start = static_cast<unsigned int>(corners.size());
        mesh.pieces.push_back({texture < numbers.size() ? numbers[texture] : 0, static_cast<int>(triangles.size() / 3),
                               static_cast<int>(unpacked.numbers.size() / 3)});
        for (const Files::Triangles::Corner& corner : unpacked.corners) {
            const float* position = corner.position;
            corners.push_back({position[0], position[1], position[2], corner.u, corner.v, corner.color});
        }
        for (const Files::Triangles::Bend& bend : unpacked.bends) {
            Ps2Host::MeshBend& result = bends.emplace_back();
            for (int i = 0; i < 3; i++) {
                result.normal[i] = bend.normal[i];
                result.shares[i] = bend.shares[i];
                result.bones[i] = static_cast<unsigned char>(bend.bones[i]);
            }
        }
        for (const int number : unpacked.numbers) {
            triangles.push_back(start + static_cast<unsigned int>(number));
        }
    }
    if (!bends.empty() && bends.size() != corners.size()) {
        SDL_LogWarn(SDL_LOG_CATEGORY_APPLICATION, "A mesh isn't drawn: only a part of it bends");
        return mesh;
    }
    if (!triangles.empty()) {
        mesh.number =
            Ps2Host::MakeMesh(corners.data(), bends.empty() ? nullptr : bends.data(), static_cast<int>(corners.size()),
                              triangles.data(), static_cast<int>(triangles.size()));
    }
    return mesh;
}

void Draw_PrepareMesh(const void* mesh, const void* textures) {
    FindMesh(mesh, textures);
}

// Without lights, the mesh keeps its own colors.
static void DrawLitMesh(const void* place, const void* textures, const DrawMeshStyle* style, const float* bones,
                        int boneCount, const DrawLights* lights) {
    static_assert(static_cast<int>(Ps2Host::Blend::kBrighten) == DRAW_BRIGHTEN);
    static_assert(static_cast<int>(Ps2Host::Blend::kContrast) == DRAW_CONTRAST);
    static_assert(static_cast<int>(Ps2Host::Blend::kAddBehind) == DRAW_ADD_BEHIND);
    const Mesh& mesh = FindMesh(place, textures);
    if (mesh.number == 0) {
        return;
    }
    Ps2Host::MeshStyle result;
    result.style.isSmooth = result.style.repeatsAcross = result.style.repeatsDown = true;
    result.style.blend = static_cast<Ps2Host::Blend>(style->blend);
    result.style.depthTest = Ps2Host::DepthTest::kNearerOrSame;
    result.style.opacity = style->limit;
    result.hidesBacks = true;
    std::copy_n(style->matrix, 16, result.matrix);
    result.tint = {style->tint[0], style->tint[1], style->tint[2], style->tint[3]};
    result.moveU = style->move[0];
    result.moveV = style->move[1];
    result.fogStart = style->fogStart;
    result.fogEnd = style->fogEnd;
    result.fogColour = style->fogColor;
    result.bones = bones;
    result.boneCount = boneCount;
    if (lights != nullptr) {
        result.isLit = true;
        std::copy_n(lights->everywhere, 3, result.everywhere);
        for (int i = 0; i < 3; i++) {
            Ps2Host::Light& light = result.lights[i];
            std::copy_n(lights->directions[i], 3, light.direction);
            light.red = lights->colors[i][0];
            light.green = lights->colors[i][1];
            light.blue = lights->colors[i][2];
        }
    }
    const auto draw = [&](const Mesh::Piece& piece, Ps2Host::OpacityTest test, bool hidesFarther) {
        result.style.texture = piece.texture;
        result.style.opacityTest = test;
        result.style.hidesFarther = hidesFarther;
        Ps2Host::DrawMesh(mesh.number, piece.first, piece.count, result);
    };
    for (const Mesh::Piece& piece : mesh.pieces) {
        if (piece.texture == 0 || piece.count == 0) {
            continue;
        }
        if (style->parts == DRAW_NOTHING_HIDDEN) {
            draw(piece, Ps2Host::OpacityTest::kAll, false);
            continue;
        }
        draw(piece, Ps2Host::OpacityTest::kMore, true);
        if (style->parts == DRAW_SOLID_HIDES) {
            draw(piece, Ps2Host::OpacityTest::kLessOrSame, false);
        }
    }
}

void Draw_Mesh(const void* place, const void* textures, const DrawMeshStyle* style) {
    DrawLitMesh(place, textures, style, nullptr, 0, nullptr);
}

void Draw_BendingMesh(const void* place, const void* textures, const DrawMeshStyle* style, const float* bones,
                      int boneCount, const DrawLights* lights) {
    DrawLitMesh(place, textures, style, bones, boneCount, lights);
}

void Draw_FreeMeshes(void) {
    for (const auto& [place, mesh] : meshes) {
        Ps2Host::FreeMesh(mesh.number);
    }
    for (const auto& [place, numbers] : packs) {
        for (const int number : numbers) {
            Ps2Host::FreeTexture(number);
        }
    }
    meshes.clear();
    packs.clear();
}

static void (*onPicture)();

void Draw_OnPicture(void (*function)()) {
    onPicture = function;
}

void Draw_ShowPicture(void) {
    Ps2Host::ShowPicture();
    if (onPicture != nullptr) {
        onPicture();
    }
}
