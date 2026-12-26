// Makes a bank of sound effects out of made-up sounds, in the form that the game's are in.
#ifndef MADE_UP_BANK_H
#define MADE_UP_BANK_H

#include <cstdint>
#include <string>
#include <vector>

namespace MadeUpBank {

using Bytes = std::vector<unsigned char>;

inline void Put(Bytes* data, size_t offset, uint32_t value, int size) {
    if (data->size() < offset + size) {
        data->resize(offset + size);
    }
    for (int i = 0; i < size; i++) {
        (*data)[offset + i] = static_cast<unsigned char>(value >> i * 8);
    }
}

// A sound that is flat: blocks of 28 equal samples of 0x1000 times the level, which is from -8 to 7.
struct Sound {
    int level, blocks;
    bool repeats = false;
    int rate = 48000;
};

struct Effect {
    int sound;
    int firstVoice, lastVoice;
    int priority = 0;
    int flags = 0;
    int volume = 0x7F, pan = 0x40;
    int lowestPitch = 0, highestPitch = 0, pitch = 0; // 128 is a semitone
    int curves = 0;
    std::vector<int> options = {}; // the bytes from 0x20
    int file = 0xFFFF;             // one that CRI's library plays
};

// A curve is pairs of a distance and a value.
using Curve = std::vector<std::pair<int, int>>;

// The list of effects, with one choice of curves: how loud, and the other.
inline Bytes MakeList(const std::vector<Effect>& effects, const Curve& loudness = {{0, 0x7F}},
                      const Curve& other = {}) {
    Bytes list;
    const uint32_t start = 0x20, table = start + static_cast<uint32_t>(effects.size()) * 0x30;
    Put(&list, 0x00, static_cast<uint32_t>(effects.size()), 4);
    Put(&list, 0x04, start, 4);
    Put(&list, 0x10, table, 4);
    Put(&list, 0x14, 1, 4);
    Put(&list, 0x1C, 0, 4);
    for (size_t i = 0; i < effects.size(); i++) {
        const Effect& effect = effects[i];
        const size_t at = start + i * 0x30;
        Put(&list, at + 0x04, effect.sound, 2);
        Put(&list, at + 0x06, effect.firstVoice, 1);
        Put(&list, at + 0x07, effect.lastVoice - effect.firstVoice, 1);
        Put(&list, at + 0x08, effect.priority, 1);
        Put(&list, at + 0x0E, effect.flags, 2);
        Put(&list, at + 0x10, effect.volume, 2);
        Put(&list, at + 0x12, effect.volume, 2);
        Put(&list, at + 0x14, effect.pan, 2);
        Put(&list, at + 0x18, effect.lowestPitch, 2);
        Put(&list, at + 0x1A, effect.highestPitch, 2);
        Put(&list, at + 0x1C, effect.pitch, 2);
        Put(&list, at + 0x1E, effect.curves, 1);
        for (size_t j = 0; j < effect.options.size(); j++) {
            Put(&list, at + 0x20 + j, effect.options[j], 1);
        }
        Put(&list, at + 0x28, effect.file, 2);
        Put(&list, at + 0x2C, 0, 4);
    }
    // The table: a choice, the two curves, and their points.
    const uint32_t points = 0x24;
    Put(&list, table + 0x04, 0x10, 4);
    Put(&list, table + 0x08, 0x14, 4);
    Put(&list, table + 0x0C, 0x1C, 4);
    const int second = other.empty() ? 0xFF : 0;
    for (int i = 0; i < 4; i++) {
        Put(&list, table + 0x10 + i, i % 2 ? second : 0, 1);
    }
    Put(&list, table + 0x14, points, 4);
    Put(&list, table + 0x1A, static_cast<uint32_t>(loudness.size()), 2);
    Put(&list, table + 0x1C, points + static_cast<uint32_t>(loudness.size()) * 4, 4);
    Put(&list, table + 0x22, static_cast<uint32_t>(other.size()), 2);
    size_t at = table + points;
    for (const Curve* curve : {&loudness, &other}) {
        for (const auto& [distance, value] : *curve) {
            Put(&list, at, distance, 2);
            Put(&list, at + 2, value, 2);
            at += 4;
        }
    }
    return list;
}

// The table of sounds, which says where each is and how it's played, and the sounds.
inline void MakeSounds(const std::vector<Sound>& sounds, Bytes* table, Bytes* samples) {
    for (size_t i = 0; i < sounds.size(); i++) {
        const Sound& sound = sounds[i];
        Put(table, i * 16, static_cast<uint32_t>(samples->size()), 4);
        Put(table, i * 16 + 4, sound.rate, 4);
        Put(table, i * 16 + 8, 0x000F, 2);     // at its loudest at once
        Put(table, i * 16 + 10, 0x7F << 6, 2); // until it's stopped, and then silent at once
        Put(table, i * 16 + 12, 0, 4);
        for (int block = 0; block < sound.blocks; block++) {
            const bool isLast = block == sound.blocks - 1;
            samples->push_back(0);
            samples->push_back(static_cast<unsigned char>((block == 0 ? 4 : 0) | (isLast ? sound.repeats ? 3 : 1 : 0)));
            samples->insert(samples->end(), 14, static_cast<unsigned char>((sound.level & 15) * 0x11));
        }
    }
}

// A bank as it is in a file: the list, the table of sounds and the sounds.
inline Bytes MakeFile(const char* tag, int number, const Bytes& list, const std::vector<Sound>& sounds) {
    Bytes table, samples, file(0x40);
    MakeSounds(sounds, &table, &samples);
    for (int i = 0; tag[i] != 0; i++) {
        file[i] = static_cast<unsigned char>(tag[i]);
    }
    Put(&file, 0x04, 0x3F8CCCCD, 4); // 1.1
    Put(&file, 0x08, number, 4);
    const auto add = [&](size_t place, const Bytes& part) {
        file.resize((file.size() + 63) / 64 * 64);
        Put(&file, place, static_cast<uint32_t>(file.size()), 4);
        file.insert(file.end(), part.begin(), part.end());
    };
    add(0x10, list);
    add(0x20, table);
    Put(&file, 0x24, static_cast<uint32_t>(table.size()), 4);
    add(0x28, samples);
    Put(&file, 0x2C, static_cast<uint32_t>(samples.size()), 4);
    return file;
}

} // namespace MadeUpBank

#endif
