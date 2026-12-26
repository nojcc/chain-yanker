#include "audio/sounds.h"

#include <algorithm>
#include <cmath>

#include "ps2host/audio.h"

namespace Ps2Host {
namespace {

const int kBlockSize = 16;
const int kBlockSamples = 28;

// The bits of a block's second byte.
const int kBlockEnds = 1;
const int kBlockRepeats = 2; // with kBlockEnds
const int kBlockIsRepeated = 4;

// Adds a block's samples. Each one builds on the two before it.
void DecodeBlock(const unsigned char* block, std::vector<short>* samples) {
    static const int kFilters[8][2] = {{0, 0}, {60, 0}, {115, -52}, {98, -55}, {122, -60}, {0, 0}, {0, 0}, {0, 0}};
    const int shift = (block[0] & 15) > 12 ? 9 : block[0] & 15;
    const int* filter = kFilters[block[0] >> 4 & 7];
    int last = samples->end()[-1], older = samples->end()[-2];
    for (int i = 0; i < kBlockSamples; i++) {
        const int bits = block[2 + i / 2] >> (i % 2 * 4) & 15;
        const int sample = (bits >= 8 ? bits - 16 : bits) * 0x1000 >> shift;
        const int decoded = sample + ((last * filter[0] + older * filter[1] + 32) >> 6);
        older = last;
        last = std::clamp(decoded, -0x8000, 0x7FFF);
        samples->push_back(static_cast<short>(last));
    }
}

// The console adds up to 8 steps to a level of up to 0x8000 at each sample. A higher shift makes a step smaller, or
// leaves out samples.
double GetSpeed(int steps, int shift) {
    return std::ldexp(steps, 11 - std::min(shift, 26)) / 0x8000 * kSoundRate;
}

} // namespace

Sound* DecodeSound(const void* data, int size) {
    const int count = size / kBlockSize;
    if (count < 1) {
        return nullptr;
    }
    auto recording = std::make_shared<Recording>();
    std::vector<short>& samples = recording->samples;
    samples.resize(kHeardSamples);
    int repeated = 0; // the block that it goes back to
    int passes = 0;
    for (int i = 0; i < count; i++) {
        const unsigned char* block = static_cast<const unsigned char*>(data) + i * kBlockSize;
        DecodeBlock(block, &samples);
        if (block[1] & kBlockIsRepeated) {
            repeated = i;
        }
        if (!(block[1] & kBlockEnds)) {
            continue;
        }
        if (!(block[1] & kBlockRepeats)) {
            break;
        }
        // What repeats can sound different the next time, because it builds on other samples. If so, that's decoded
        // too, until it stays the same.
        const int length = (i - repeated + 1) * kBlockSamples;
        const auto end = samples.end();
        if (std::equal(end - 2, end, end - 2 - length) || ++passes == 8) {
            recording->repeated = length;
            for (int j = 1; j < kHeardSamples; j++) {
                samples.push_back(samples.end()[-length]);
            }
            break;
        }
        i = repeated - 1;
    }
    samples.shrink_to_fit();
    recording->end = static_cast<int>(samples.size()) - (kHeardSamples - 1);
    return new Sound{recording};
}

void FreeSound(Sound* sound) {
    delete sound;
}

Envelope ReadEnvelope(int attackDecaySustain, int sustainRelease) {
    const auto bits = [](int word, int place, int count) { return word >> place & ((1 << count) - 1); };
    const int first = attackDecaySustain, second = sustainRelease;
    const bool isFalling = bits(second, 14, 1) != 0;
    const int sustain = isFalling ? bits(second, 6, 2) - 8 : 7 - bits(second, 6, 2);
    Envelope envelope;
    envelope.attack = {GetSpeed(7 - bits(first, 8, 2), bits(first, 10, 5)), bits(first, 15, 1) != 0};
    envelope.decay = {GetSpeed(-8, bits(first, 4, 4)), true};
    envelope.sustainLevel = (bits(first, 0, 4) + 1) / 16.0;
    envelope.sustain = {GetSpeed(sustain, bits(second, 8, 5)), bits(second, 15, 1) != 0};
    envelope.release = {GetSpeed(-8, bits(second, 0, 5)), bits(second, 5, 1) != 0};
    // The slowest of each doesn't move at all.
    if (bits(first, 8, 7) == 0x7F) {
        envelope.attack.speed = 0;
    }
    if (bits(second, 6, 7) == 0x7F) {
        envelope.sustain.speed = 0;
    }
    if (bits(second, 0, 5) == 0x1F) {
        envelope.release.speed = 0;
    }
    return envelope;
}

} // namespace Ps2Host
