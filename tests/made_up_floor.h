// Makes up the floors and walls of a room, as its file has them.
#ifndef TESTS_MADE_UP_FLOOR_H
#define TESTS_MADE_UP_FLOOR_H

#include <array>
#include <vector>

#include "made_up_model.h"

constexpr uint32_t kSquare = 1, kOff = 2; // a face's flags

struct Face {
    std::vector<uint32_t> corners;
    uint32_t normal;
    // Which corners have the lowest and the highest x, y and z.
    std::vector<uint32_t> ends;
    uint32_t info;
    uint32_t flags = 0;
};

inline Bytes Places(const std::vector<std::vector<float>>& places) {
    std::vector<uint32_t> words;
    for (const std::vector<float>& place : places) {
        for (const float value : place) {
            words.push_back(Float(value));
        }
    }
    return Words(words);
}

// The cells are in one row along x. The sizes are the lowest place, the highest, and a cell's.
inline Bytes MakeFloorFile(const std::vector<Face>& faces, const Bytes& corners, const Bytes& normals,
                           const Bytes& infos, const Bytes& cells, const Bytes& numbers,
                           const std::array<float, 9>& sizes, uint32_t columns) {
    Bytes list;
    for (const Face& face : faces) {
        uint32_t ends = 0;
        for (uint32_t i = 0; i < 6; i++) {
            ends |= face.ends[i] << i * 2;
        }
        Append(&list, Words({face.corners[0] | face.corners[1] << 16, face.corners[2] | face.corners[3] << 16,
                             face.normal | ends << 16, face.info, face.flags}));
    }
    Bytes data(0x70);
    const auto add = [&data](uint32_t at, const Bytes& part) {
        Put32(&data, at, static_cast<uint32_t>(data.size()));
        Append(&data, part);
    };
    add(0x04, infos);
    add(0x08, corners);
    add(0x0C, normals);
    add(0x10, list);
    add(0x14, cells);
    add(0x18, numbers);
    for (uint32_t i = 0; i < sizes.size(); i++) {
        Put32(&data, 0x30 + i * 4, Float(sizes[i]));
    }
    Put32(&data, 0x60, columns | 1 << 16);
    Put32(&data, 0x64, 1);
    return data;
}

#endif
