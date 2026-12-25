// Makes ADX files from computed sound, for the tests. The keys are made up too.
#ifndef TESTS_MADE_UP_SOUND_H
#define TESTS_MADE_UP_SOUND_H

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <string>
#include <vector>

#include "bindings/adx.h"
#include "made_up_game.h"

constexpr int kSoundRate = 48000;
constexpr const char* kKeyWord = "made up";

// The table that a key is worked out with: 1,024 numbers of the C library's kind of random.
inline std::vector<short> KeyTable() {
    std::vector<short> table(ADX_TABLE_LENGTH);
    uint32_t next = 1;
    for (short& number : table) {
        next = next * 1103515245 + 12345;
        number = static_cast<short>(next >> 16 & 0x7FFF);
    }
    return table;
}

inline AdxKey MadeUpKey() {
    return Adx_MakeKey(kKeyWord, KeyTable().data());
}

inline void PutBig(Bytes* data, size_t offset, uint32_t value, int size) {
    for (int i = 0; i < size; i++) {
        (*data)[offset + i] = static_cast<unsigned char>(value >> 8 * (size - 1 - i));
    }
}

// Tones of these frequencies, one for each channel, in turn.
inline std::vector<short> MakeTones(const std::vector<double>& frequencies, int length, double volume = 8000) {
    std::vector<short> samples;
    for (int i = 0; i < length; i++) {
        for (const double frequency : frequencies) {
            const double angle = 6.283185307179586 * std::fmod(frequency * i / kSoundRate, 1);
            samples.push_back(static_cast<short>(std::lround(volume * std::sin(angle))));
        }
    }
    return samples;
}

struct AdxOptions {
    int channels = 1;
    int loopStart = 0, loopEnd = 0; // no loop if both are 0
    bool isScrambled = false;
    int cutoff = 700;
};

inline Bytes MakeAdxHeader(int length, const AdxOptions& options) {
    constexpr int kDataOffset = 0x60;
    Bytes data(kDataOffset);
    PutBig(&data, 0, 0x8000, 2);
    PutBig(&data, 2, kDataOffset - 4, 2);
    data[4] = 3;
    data[5] = 18;
    data[6] = 4;
    data[7] = static_cast<unsigned char>(options.channels);
    PutBig(&data, 8, kSoundRate, 4);
    PutBig(&data, 12, static_cast<uint32_t>(length), 4);
    PutBig(&data, 16, static_cast<uint32_t>(options.cutoff), 2);
    data[18] = 4;
    data[19] = options.isScrambled ? 8 : 0;
    if (options.loopEnd > 0) {
        const auto bytes = [&](int sample) {
            return static_cast<uint32_t>(kDataOffset + (sample + 31) / 32 * 18 * options.channels);
        };
        PutBig(&data, 34, 1, 2);
        PutBig(&data, 36, 1, 4);
        PutBig(&data, 40, static_cast<uint32_t>(options.loopStart), 4);
        PutBig(&data, 44, bytes(options.loopStart), 4);
        PutBig(&data, 48, static_cast<uint32_t>(options.loopEnd), 4);
        PutBig(&data, 52, bytes(options.loopEnd), 4);
    }
    std::copy_n("(c)CRI", 6, data.begin() + kDataOffset - 6);
    return data;
}

// Encodes samples. For each block it takes the smallest scale that reaches every sample, so that
// what is decoded again is close.
inline Bytes MakeAdx(const std::vector<short>& samples, const AdxOptions& options = {}) {
    const int length = static_cast<int>(samples.size()) / options.channels;
    Bytes data = MakeAdxHeader(length, options);
    AdxInfo info;
    CHECK(Adx_ReadHeader(data.data(), data.size(), &info) == nullptr);
    const AdxKey key = MadeUpKey();
    int scramble = key.start;
    int last[2][2] = {};
    for (int start = 0; start < length; start += 32) {
        for (int channel = 0; channel < options.channels; channel++) {
            const auto encode = [&](int scale, Bytes* block, int history[2]) {
                int worst = 0;
                for (int i = 0; i < 32; i++) {
                    const int at = std::min(start + i, length - 1) * options.channels + channel;
                    const int guess = (info.factors[0] * history[0] + info.factors[1] * history[1]) >> 12;
                    const int wanted = static_cast<int>(std::lround(double(samples[at] - guess) / scale));
                    const int bits = std::clamp(wanted, -8, 7);
                    const int sample = std::clamp(guess + bits * scale, -32768, 32767);
                    worst = std::max(worst, std::abs(sample - samples[at]));
                    history[1] = history[0];
                    history[0] = sample;
                    (*block)[2 + i / 2] |= static_cast<unsigned char>((bits & 15) << (i % 2 ? 0 : 4));
                }
                return worst;
            };
            int scale = 1;
            for (;; scale++) {
                Bytes block(18);
                int history[2] = {last[channel][0], last[channel][1]};
                if (scale == 0x2000 || encode(scale, &block, history) <= scale) {
                    int stored = scale - 1;
                    if (options.isScrambled) {
                        stored ^= scramble;
                        scramble = (scramble * key.factor + key.step) & 0x7FFF;
                    }
                    PutBig(&block, 0, static_cast<uint32_t>(stored), 2);
                    data.insert(data.end(), block.begin(), block.end());
                    std::copy_n(history, 2, last[channel]);
                    break;
                }
            }
        }
    }
    // The mark that ends a file, in a block of its own.
    const size_t end = data.size();
    data.resize(end + 18);
    PutBig(&data, end, 0x8001, 2);
    PutBig(&data, end + 2, 14, 2);
    return data;
}

// Decodes a whole file, once.
inline std::vector<short> DecodeAdx(const Bytes& data, const AdxKey& key) {
    AdxInfo info;
    CHECK(Adx_ReadHeader(data.data(), data.size(), &info) == nullptr);
    AdxState state = Adx_Start(&info, &key);
    const int blocks = (info.length + 31) / 32;
    std::vector<short> samples(static_cast<size_t>(blocks) * 32 * info.channels);
    CHECK(Adx_Decode(&info, &key, &state, data.data() + info.dataOffset, blocks, samples.data()) == blocks);
    samples.resize(static_cast<size_t>(info.length) * info.channels);
    return samples;
}

#endif
