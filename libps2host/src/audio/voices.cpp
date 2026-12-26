#include "audio/voices.h"

#include <algorithm>
#include <cmath>
#include <mutex>

#include "audio/sounds.h"
#include "ps2host/audio.h"

namespace Ps2Host {
namespace {

// The part of the envelope that a voice is in.
enum class Part { Off, Attack, Decay, Sustain, Release };

struct Voice {
    std::shared_ptr<const Recording> recording; // stays until the next one, so that the audio thread never frees it
    double place;                               // of the first sample that is heard, and how far it is to the next
    Part part;
    double level;

    // What a program sets.
    double step; // from one place to the next
    Envelope envelope;
    float volumes[2]; // on the left and on the right
};

// Held only to change or mix, because the audio thread waits for it.
std::mutex lock;
Voice voices[kVoiceCount];

// The weights of the four samples around a place, for 256 places between two samples. They're a bell curve around it.
struct Weights {
    float weights[256][kHeardSamples];

    Weights() {
        const double kWidth = 0.317;
        for (int i = 0; i < 256; i++) {
            double curve[kHeardSamples], sum = 0;
            for (int j = 0; j < kHeardSamples; j++) {
                const double distance = 1 + i / 256.0 - j;
                curve[j] = std::exp(-distance * distance / (2 * kWidth));
                sum += curve[j];
            }
            for (int j = 0; j < kHeardSamples; j++) {
                weights[i][j] = static_cast<float>(curve[j] / sum);
            }
        }
    }
};

float Hear(const Recording& recording, double place) {
    static const Weights table;
    const int first = static_cast<int>(place);
    const float* weights = table.weights[static_cast<int>((place - first) * 256)];
    float sum = 0;
    for (int i = 0; i < kHeardSamples; i++) {
        sum += recording.samples[static_cast<size_t>(first + i)] * weights[i];
    }
    return sum;
}

const Slope& GetSlope(const Voice& voice) {
    switch (voice.part) {
    case Part::Attack:
        return voice.envelope.attack;
    case Part::Decay:
        return voice.envelope.decay;
    case Part::Sustain:
        return voice.envelope.sustain;
    default:
        return voice.envelope.release;
    }
}

// Moves the level on by one sample.
void MoveLevel(Voice& voice) {
    const double kSilent = 1.0 / 0x8000; // too quiet for a 16-bit sample
    const Slope& slope = GetSlope(voice);
    double change = slope.speed / kSoundRate;
    if (slope.isCurved) {
        change *= change < 0 ? voice.level : voice.level > 0.75 ? 0.25 : 1;
    }
    voice.level = std::clamp(voice.level + change, 0.0, 1.0);
    if (voice.part == Part::Attack && voice.level == 1) {
        voice.part = Part::Decay;
    }
    if (voice.part == Part::Decay && voice.level <= voice.envelope.sustainLevel) {
        voice.part = Part::Sustain;
    }
    if (voice.part == Part::Release && voice.level < kSilent) {
        voice.part = Part::Off;
    }
}

void AddVoice(Voice& voice, float* sums) {
    for (int i = 0; i < kSoundBlockLength && voice.part != Part::Off; i++) {
        const Recording& recording = *voice.recording;
        const float sample = Hear(recording, voice.place) * static_cast<float>(voice.level);
        sums[i * 2] += sample * voice.volumes[0];
        sums[i * 2 + 1] += sample * voice.volumes[1];
        MoveLevel(voice);
        voice.place += voice.step;
        if (voice.place >= recording.end) {
            voice.place -= recording.repeated;
            voice.part = recording.repeated > 0 ? voice.part : Part::Off;
        }
    }
}

Voice* GetVoice(int voice) {
    return voice >= 0 && voice < kVoiceCount ? &voices[voice] : nullptr;
}

} // namespace

void StartVoice(int index, const Sound* sound) {
    std::shared_ptr<const Recording> recording = sound->recording; // then the one before, to free it without the lock
    const std::lock_guard guard(lock);
    if (Voice* voice = GetVoice(index)) {
        voice->recording.swap(recording);
        voice->place = 0;
        voice->part = Part::Attack;
        voice->level = 0;
    }
}

void StopVoice(int index) {
    const std::lock_guard guard(lock);
    Voice* voice = GetVoice(index);
    if (voice && voice->part != Part::Off) {
        voice->part = voice->level > 0 ? Part::Release : Part::Off;
    }
}

bool IsVoicePlaying(int index) {
    const std::lock_guard guard(lock);
    const Voice* voice = GetVoice(index);
    return voice && voice->part != Part::Off;
}

void SetVoiceRate(int index, double rate) {
    const std::lock_guard guard(lock);
    if (Voice* voice = GetVoice(index)) {
        voice->step = std::clamp(rate / kSoundRate, 0.0, 4.0);
    }
}

void SetVoiceEnvelope(int index, const Envelope& envelope) {
    const std::lock_guard guard(lock);
    if (Voice* voice = GetVoice(index)) {
        voice->envelope = envelope;
    }
}

void SetVoiceVolume(int index, float left, float right) {
    const std::lock_guard guard(lock);
    if (Voice* voice = GetVoice(index)) {
        voice->volumes[0] = std::clamp(left, -1.0f, 1.0f);
        voice->volumes[1] = std::clamp(right, -1.0f, 1.0f);
    }
}

void AddVoices(float* sums) {
    const std::lock_guard guard(lock);
    for (Voice& voice : voices) {
        AddVoice(voice, sums);
    }
}

} // namespace Ps2Host
