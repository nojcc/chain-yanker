// Makes small made-up games for the tests.
#ifndef TESTS_MADE_UP_GAME_H
#define TESTS_MADE_UP_GAME_H

#include <cstdint>
#include <cstdio>
#include <cstring>
#include <filesystem>
#include <string>
#include <vector>

#include <SDL3/SDL.h>

using Bytes = std::vector<unsigned char>;

inline int sFailures;
inline std::filesystem::path sFolder;

#define CHECK(condition)                                                                                               \
    do {                                                                                                               \
        if (!(condition)) {                                                                                            \
            std::fprintf(stderr, "%s:%d: failed: %s\n", __FILE__, __LINE__, #condition);                               \
            sFailures++;                                                                                               \
        }                                                                                                              \
    } while (0)

inline void Put32(Bytes* data, size_t offset, uint32_t value) {
    for (int i = 0; i < 4; i++) {
        (*data)[offset + i] = static_cast<unsigned char>(value >> (8 * i));
    }
}

inline Bytes Pattern(size_t size, unsigned char seed) {
    Bytes data(size);
    for (size_t i = 0; i < size; i++) {
        data[i] = static_cast<unsigned char>(seed + i * 7 + i / 256);
    }
    return data;
}

// Each file starts on a sector, as on the disc. The space between is 0xEE, so a
// read that goes past the end of a file shows.
inline Bytes MakeAfs(const std::vector<Bytes>& files) {
    Bytes data(2048, 0);
    std::memcpy(data.data(), "AFS", 4);
    Put32(&data, 4, static_cast<uint32_t>(files.size()));
    for (size_t i = 0; i < files.size(); i++) {
        Put32(&data, 8 + i * 8, static_cast<uint32_t>(data.size()));
        Put32(&data, 12 + i * 8, static_cast<uint32_t>(files[i].size()));
        data.insert(data.end(), files[i].begin(), files[i].end());
        data.resize((data.size() + 2047) / 2048 * 2048, 0xEE);
    }
    return data;
}

struct Entry {
    unsigned char type;
    uint32_t name;
    uint32_t value;
    uint32_t size = 0;
};

inline Bytes MakeList(const std::string& names, const std::vector<Entry>& entries) {
    Bytes data(16);
    std::memcpy(data.data(), "FST", 4);
    Put32(&data, 4, 0x3F800000);
    Put32(&data, 8, 16);
    Put32(&data, 12, static_cast<uint32_t>(16 + names.size()));
    data.insert(data.end(), names.begin(), names.end());
    for (const Entry& entry : entries) {
        const size_t offset = data.size();
        data.resize(offset + 12);
        data[offset] = entry.type;
        const uint32_t units = (entry.size + 15) / 16;
        data[offset + 1] = static_cast<unsigned char>(units >> 16);
        data[offset + 2] = static_cast<unsigned char>(units);
        data[offset + 3] = static_cast<unsigned char>(units >> 8);
        Put32(&data, offset + 4, entry.name);
        Put32(&data, offset + 8, entry.value);
    }
    return data;
}

inline std::string Save(const char* name, const Bytes& data) {
    const std::string path = (sFolder / name).string();
    CHECK(SDL_SaveFile(path.c_str(), data.data(), data.size()));
    return path;
}

inline void MakeFolder() {
    sFolder = std::filesystem::temp_directory_path() /
              ("chain-yanker-test-" + std::to_string(SDL_GetTicksNS()) + "-" + std::to_string(SDL_rand_bits()));
    std::filesystem::create_directories(sFolder);
}

// Deletes the folder. Returns what the test should exit with.
inline int Finish() {
    std::filesystem::remove_all(sFolder);
    if (sFailures) {
        std::fprintf(stderr, "%d checks failed\n", sFailures);
    }
    return sFailures ? 1 : 0;
}

#endif
