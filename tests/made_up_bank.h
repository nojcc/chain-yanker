// Makes the samples of a bank out of made-up sounds, in the form that the game's are in.
#ifndef MADE_UP_BANK_H
#define MADE_UP_BANK_H

#include <cstdint>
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

} // namespace MadeUpBank

#endif
