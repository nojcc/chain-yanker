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

#endif
