// Makes models like the game's, with made-up triangles.
#ifndef TESTS_MADE_UP_MODEL_H
#define TESTS_MADE_UP_MODEL_H

#include <algorithm>
#include <cmath>
#include <cstring>
#include <iterator>
#include <string>
#include <utility>
#include <vector>

#include "made_up_game.h"

inline uint32_t Float(float value) {
    uint32_t bits;
    std::memcpy(&bits, &value, sizeof(bits));
    return bits;
}

inline uint32_t Pair(int low, int high) {
    return static_cast<uint32_t>(low & 0xFFFF) | static_cast<uint32_t>(high) << 16;
}

// The vertices of a model's lists, all in one block. Each list starts at a multiple of 16.
inline Bytes MakePiece(int texture, int vertices, bool hasWeights) {
    const uint32_t count = static_cast<uint32_t>(vertices);
    const auto round = [](uint32_t size) { return (size + 15) / 16 * 16; };
    const uint32_t positions = 0x20, normals = positions + round(count * (hasWeights ? 16 : 8));
    const uint32_t coordinates = normals + (hasWeights ? round(count * 4) : 0);
    const uint32_t colors = coordinates + round(count * 4), weights = colors + round(count * 4);
    Bytes data = Words({positions, hasWeights ? normals : 0, coordinates, colors, hasWeights ? weights : 0,
                        Pair(vertices, texture), 0, 0});
    data.resize(weights + (hasWeights ? round(count * 8) : 0));
    for (uint32_t i = 0; hasWeights && i < count; i++) {
        // The first number isn't used. Then come the second bone and the first: each number is four times the bone's.
        const unsigned char entry[8] = {0, 4, 0, 0, 60, 40, 0, 0};
        std::memcpy(&data[weights + i * 8], entry, sizeof(entry));
    }
    return data;
}

struct MadeUpMesh {
    std::string name;
    uint32_t flags;
    Bytes bones; // 16 bytes each
    std::vector<Bytes> pieces;
};

// The triangles come first, so the way from a description to them is backwards.
inline Bytes MakeModel(const std::vector<MadeUpMesh>& meshes) {
    const uint32_t count = static_cast<uint32_t>(meshes.size());
    Bytes data = Words({0x006C646D, 3, count, 0});
    data.resize((0x10 + count * 4 + 15) / 16 * 16);
    std::vector<uint32_t> places;
    for (const MadeUpMesh& mesh : meshes) {
        const uint32_t start = static_cast<uint32_t>(data.size()), pieces = static_cast<uint32_t>(mesh.pieces.size());
        places.push_back(start);
        const uint32_t bones = (0x20 + pieces * 4 + 15) / 16 * 16;
        Append(&data,
               Words({0x0068736D, bones, static_cast<uint32_t>(mesh.bones.size() / 16) | pieces << 16, 0, 0, 0, 0, 0}));
        data.resize(start + bones);
        Append(&data, mesh.bones);
        for (uint32_t i = 0; i < pieces; i++) {
            Put32(&data, start + 0x20 + i * 4, static_cast<uint32_t>(data.size()) - start);
            Append(&data, mesh.pieces[i]);
        }
    }
    for (uint32_t i = 0; i < count; i++) {
        const uint32_t description = static_cast<uint32_t>(data.size());
        Put32(&data, 0x10 + i * 4, description);
        data.resize(data.size() + 0x70);
        Put32(&data, description, places[i] - description);
        std::memcpy(&data[description + 8], meshes[i].name.data(), std::min<size_t>(meshes[i].name.size(), 8));
        Put32(&data, description + 0x34, meshes[i].flags);
    }
    return data;
}

// A square in one color that faces z, with its middle at 0. It has the whole texture on it.
inline Bytes MakeQuad(int texture, float half, uint32_t color) {
    Bytes data = MakePiece(texture, 4, false);
    const int size = static_cast<int>(std::lround(half * 100));
    // The strip's first two vertices end no triangle. The mark of the others says which way round theirs is.
    const int marks[4] = {0x8000, 0x8000, 1, 0};
    for (uint32_t i = 0; i < 4; i++) {
        const bool isRight = i & 1, isLow = i & 2;
        Put32(&data, 0x20 + i * 8, Pair(isRight ? size : -size, isLow ? -size : size));
        Put32(&data, 0x24 + i * 8, Pair(0, marks[i]));
        Put32(&data, 0x40 + i * 4, Pair(isRight ? 4096 : 0, isLow ? 4096 : 0));
        Put32(&data, 0x50 + i * 4, color);
    }
    return data;
}

constexpr uint32_t kPlain = 0x80808080; // leaves a texture's colors as they are, and has full opacity
constexpr uint32_t kSky = 0x302010;

// The game's 16-bit floats, for a few values: a sign, 5 bits of exponent and 10 of fraction.
inline uint32_t Half(float value) {
    int exponent;
    const float fraction = std::frexp(value, &exponent);
    return value == 0 ? 0 : static_cast<uint32_t>((exponent + 14) << 10 | static_cast<int>((fraction * 2 - 1) * 1024));
}

// A texture of 16 by 16 with one color on its left and one on its right.
inline Bytes MakeHalves(uint32_t left, uint32_t right) {
    Bytes pixels(128);
    for (size_t i = 0; i < pixels.size(); i++) {
        pixels[i] = i % 8 < 4 ? 0x00 : 0x11;
    }
    std::vector<uint32_t> colors(16, right);
    colors[0] = left;
    return MakeImage(4, 16, 16, pixels, Words(colors));
}

// The textures of a room. They all have the same size.
inline Bytes MakeTexturePack(const std::vector<Bytes>& textures) {
    const uint32_t count = static_cast<uint32_t>(textures.size()), size = static_cast<uint32_t>(textures[0].size());
    const uint32_t start = (0x10 + count * 4 + 15) / 16 * 16;
    Bytes pack = Words({0x00584D54, count, 0, 0});
    pack.resize(start);
    for (uint32_t i = 0; i < count; i++) {
        CHECK(textures[i].size() == size && size % 16 == 0);
        Put32(&pack, 0x10 + i * 4, start + i * size);
        Append(&pack, textures[i]);
    }
    return pack;
}

// Eight settings, all the same: half as much red for scenery, a sky, and fog between 10 and 50. The fog in area 7 is
// another one, and goes from 0 to 40. Lights have 0x70 bytes each.
inline Bytes MakeLights(const Bytes& lights = {}, float ambient = 0) {
    Bytes setting(0x70 + 0x104 + 4);
    const std::pair<uint32_t, uint32_t> values[] = {{0x00, Float(0.5f)}, {0x04, Float(1)},   {0x08, Float(1)},
                                                    {0x30, kSky},        {0x34, 0x00C08040}, {0x40, Float(10)},
                                                    {0x44, Float(50)}};
    for (const auto& [offset, value] : values) {
        Put32(&setting, offset, value);
    }
    const uint32_t areas[] = {1, 0x604020, Float(0), Float(40), 7};
    for (uint32_t i = 0; i < std::size(areas); i++) {
        Put32(&setting, 0x70 + i * 4, areas[i]);
    }
    for (uint32_t i = 0; i < 3; i++) {
        Put32(&setting, 0x10 + i * 4, Float(ambient));
    }
    Put32(&setting, 0x174, static_cast<uint32_t>(lights.size() / 0x70));
    Append(&setting, lights);
    Bytes data = Text(kLightsFormat);
    data.resize(4);
    for (int i = 0; i < 8; i++) {
        Append(&data, setting);
    }
    return data;
}

// A room with a square of 1 by 1 at this place, with its front to z, and one of half that size 1 further along x.
constexpr uint32_t kSignColor = 0x402000;
inline Bytes MakeStreet(float x, float y, float z) {
    const Bytes bones = Words({0, 0, 0, Pair(-1, -1)});
    Bytes model =
        MakeModel({{"part", 0, bones, {MakeQuad(0, 0.5f, kPlain)}}, {"part", 0, bones, {MakeQuad(1, 0.25f, kPlain)}}});
    for (uint32_t i = 0; i < 2; i++) {
        uint32_t record;
        std::memcpy(&record, &model[0x10 + i * 4], 4);
        const float values[] = {1, 1, 1, 0, 0, 0, x + static_cast<float>(i), y, z};
        for (uint32_t j = 0; j < std::size(values); j++) {
            Put32(&model, record + 0x10 + j * 4, Float(values[j]));
        }
        Put32(&model, record + 0x44, Float(100)); // how far away it's drawn
    }
    const Bytes textures = MakeTexturePack(
        {MakeHalves(0x80286496, 0x80286496), MakeHalves(0x80000000 | kSignColor, 0x80000000 | kSignColor)});
    return MakeNamedPack({{kSizesTag, Words({2 | 2 << 16, 0x2000, 0, 0x4000, 2 | 2 << 16})},
                          {kSceneryTag, MakeNamedPack({{kTexturesTag, textures}, {kModelsTag, model}})},
                          {kLightsTag, MakeLights()}});
}

// The table with the places where rooms start: a room that nothing uses, then this one. Both have one place.
inline Bytes MakePlaces(int room, float x, float y, float z, float angle) {
    Bytes data = Words({2, 0, 0x20, 0, 0x777 | 1 << 16, static_cast<uint32_t>(room) | 1 << 16 | 1 << 24, 0, 0});
    data.resize(0x20 + 0x30);
    Append(&data, Words({Float(x), Float(y), Float(z), Float(angle)}));
    data.resize(0x20 + 0x30 * 2);
    return data;
}

#endif
