#include "audio/voices.h"

#include <algorithm>
#include <cmath>
#include <cstring>
#include <mutex>

#include "ps2host/audio.h"

namespace Ps2Host {
namespace {

const int kBlockSize = 16;
const int kBlockSamples = 28;
const int kPitchOne = 0x1000;
const int kFullLevel = 0x7FFF;

enum class Phase { Off, Attack, Decay, Sustain, Release };

struct Voice {
    // What a program sets.
    int pitch;
    int envelope[2]; // ADSR1 and ADSR2
    int volumes[2];  // on the left and on the right

    // The block that plays, and the one it repeats from.
    int address;
    int repeatAddress;
    int flags;
    short block[kBlockSamples];
    int position; // the next sample of the block

    short last[4]; // the samples around the place that is heard, the newest last
    int step;      // how far that place is between two samples, of kPitchOne

    Phase phase;
    int level;   // of the envelope, up to kFullLevel
    int counter; // to the envelope's next change
};

// Held only to copy or mix, because the audio thread waits for it.
std::mutex lock;
Voice voices[kVoiceCount];
unsigned char memory[kSoundMemorySize];

// The bits of a block's second byte.
const int kBlockEnds = 1;
const int kBlockRepeats = 2; // with kBlockEnds
const int kBlockIsRepeated = 4;

void DecodeBlock(Voice& voice) {
    static const int kFilters[8][2] = {{0, 0}, {60, 0}, {115, -52}, {98, -55}, {122, -60}, {0, 0}, {0, 0}, {0, 0}};
    const unsigned char* data = &memory[voice.address];
    const int shift = (data[0] & 15) > 12 ? 9 : data[0] & 15;
    const int* filter = kFilters[data[0] >> 4 & 7];
    int old = voice.block[kBlockSamples - 1], older = voice.block[kBlockSamples - 2];
    for (int i = 0; i < kBlockSamples; i++) {
        const int bits = data[2 + i / 2] >> (i % 2 * 4) & 15;
        const int sample = (bits >= 8 ? bits - 16 : bits) * 0x1000 >> shift;
        const int decoded = sample + ((old * filter[0] + older * filter[1] + 32) >> 6);
        older = old;
        old = std::clamp(decoded, -0x8000, 0x7FFF);
        voice.block[i] = static_cast<short>(old);
    }
    voice.flags = data[1];
    if (voice.flags & kBlockIsRepeated) {
        voice.repeatAddress = voice.address;
    }
    voice.position = 0;
}

void TakeSample(Voice& voice) {
    if (voice.position == kBlockSamples) {
        if (voice.flags & kBlockEnds) {
            voice.address = voice.repeatAddress;
            if (!(voice.flags & kBlockRepeats)) {
                voice.phase = Phase::Off;
            }
        } else {
            voice.address = (voice.address + kBlockSize) % kSoundMemorySize;
        }
        DecodeBlock(voice);
    }
    std::copy(voice.last + 1, voice.last + 4, voice.last);
    voice.last[3] = voice.block[voice.position++];
}

// The weights of the four samples around a place, for 256 places between two samples. They're a bell curve around it.
struct Weights {
    float weights[256][4];

    Weights() {
        const double kWidth = 0.317;
        for (int i = 0; i < 256; i++) {
            double curve[4], sum = 0;
            for (int j = 0; j < 4; j++) {
                const double distance = 1 + i / 256.0 - j;
                curve[j] = std::exp(-distance * distance / (2 * kWidth));
                sum += curve[j];
            }
            for (int j = 0; j < 4; j++) {
                weights[i][j] = static_cast<float>(curve[j] / sum);
            }
        }
    }
};

float Smooth(const Voice& voice) {
    static const Weights table;
    const float* weights = table.weights[voice.step * 256 / kPitchOne];
    float sum = 0;
    for (int i = 0; i < 4; i++) {
        sum += voice.last[i] * weights[i];
    }
    return sum;
}

// How a part of the envelope changes the level. A higher shift is slower, and so is a higher step.
struct Slope {
    int shift;
    int step;
    bool isFalling;
    bool isExponential;
    bool isStill;
};

Slope GetSlope(const Voice& voice) {
    const int first = voice.envelope[0], second = voice.envelope[1];
    switch (voice.phase) {
    case Phase::Attack:
        return {first >> 10 & 31, first >> 8 & 3, false, (first & 0x8000) != 0, (first >> 8 & 0x7F) == 0x7F};
    case Phase::Decay:
        return {first >> 4 & 15, 0, true, true, false};
    case Phase::Sustain:
        return {second >> 8 & 31, second >> 6 & 3, (second & 0x4000) != 0, (second & 0x8000) != 0,
                (second >> 6 & 0x7F) == 0x7F};
    default:
        return {second & 31, 0, true, (second & 0x20) != 0, (second & 31) == 31};
    }
}

void StepEnvelope(Voice& voice) {
    const Slope slope = GetSlope(voice);
    if (slope.isStill) {
        return;
    }
    int change = (slope.isFalling ? slope.step - 8 : 7 - slope.step) * (1 << std::max(0, 11 - slope.shift));
    int wait = 0x8000 >> std::max(0, slope.shift - 11);
    if (slope.isExponential && slope.isFalling) {
        change = change * voice.level >> 15;
    } else if (slope.isExponential && voice.level > 0x6000) {
        // It rises at a quarter of the speed from here.
        change /= slope.shift < 10 ? 4 : slope.shift == 10 ? 2 : 1;
        wait /= slope.shift < 10 ? 1 : slope.shift == 10 ? 2 : 4;
    }
    voice.counter += std::max(wait, 1);
    if (voice.counter < 0x8000) {
        return;
    }
    voice.counter = 0;
    voice.level = std::clamp(voice.level + change, 0, kFullLevel);
    if (voice.phase == Phase::Attack && voice.level == kFullLevel) {
        voice.phase = Phase::Decay;
    }
    if (voice.phase == Phase::Decay && voice.level <= ((voice.envelope[0] & 15) + 1) * 0x800) {
        voice.phase = Phase::Sustain;
    }
    if (voice.phase == Phase::Release && voice.level == 0) {
        voice.phase = Phase::Off;
    }
}

void AddVoice(Voice& voice, float* sums) {
    for (int i = 0; i < kSoundBlockLength && voice.phase != Phase::Off; i++) {
        const float sample = Smooth(voice) * static_cast<float>(voice.level) / 0x8000;
        sums[i * 2] += sample * static_cast<float>(voice.volumes[0]) / 0x4000;
        sums[i * 2 + 1] += sample * static_cast<float>(voice.volumes[1]) / 0x4000;
        StepEnvelope(voice);
        voice.step += voice.pitch;
        for (; voice.step >= kPitchOne; voice.step -= kPitchOne) {
            TakeSample(voice);
        }
    }
}

Voice* GetVoice(int voice) {
    return voice >= 0 && voice < kVoiceCount ? &voices[voice] : nullptr;
}

} // namespace

bool WriteSoundMemory(int address, const void* data, int size) {
    if (address < 0 || size < 0 || address > kSoundMemorySize || size > kSoundMemorySize - address) {
        return false;
    }
    const std::lock_guard guard(lock);
    std::memcpy(&memory[address], data, static_cast<size_t>(size));
    return true;
}

void StartVoice(int index, int address) {
    const std::lock_guard guard(lock);
    if (Voice* voice = GetVoice(index)) {
        voice->address = voice->repeatAddress = address & (kSoundMemorySize - 1) & ~(kBlockSize - 1);
        std::fill_n(voice->block, kBlockSamples, short(0));
        std::fill_n(voice->last, 4, short(0));
        DecodeBlock(*voice);
        voice->step = 0;
        voice->phase = Phase::Attack;
        voice->level = 0;
        voice->counter = 0;
    }
}

void StopVoice(int index) {
    const std::lock_guard guard(lock);
    Voice* voice = GetVoice(index);
    if (voice && voice->phase != Phase::Off) {
        voice->phase = voice->level > 0 ? Phase::Release : Phase::Off;
        voice->counter = 0;
    }
}

bool IsVoicePlaying(int index) {
    const std::lock_guard guard(lock);
    const Voice* voice = GetVoice(index);
    return voice && voice->phase != Phase::Off;
}

void SetVoicePitch(int index, int pitch) {
    const std::lock_guard guard(lock);
    if (Voice* voice = GetVoice(index)) {
        voice->pitch = std::clamp(pitch, 0, 0x3FFF);
    }
}

void SetVoiceEnvelope(int index, int attackDecaySustain, int sustainRelease) {
    const std::lock_guard guard(lock);
    if (Voice* voice = GetVoice(index)) {
        voice->envelope[0] = attackDecaySustain & 0xFFFF;
        voice->envelope[1] = sustainRelease & 0xFFFF;
    }
}

void SetVoiceVolume(int index, int left, int right) {
    const std::lock_guard guard(lock);
    if (Voice* voice = GetVoice(index)) {
        voice->volumes[0] = std::clamp(left, -0x4000, 0x3FFF);
        voice->volumes[1] = std::clamp(right, -0x4000, 0x3FFF);
    }
}

void AddVoices(float* sums) {
    const std::lock_guard guard(lock);
    for (Voice& voice : voices) {
        AddVoice(voice, sums);
    }
}

} // namespace Ps2Host
