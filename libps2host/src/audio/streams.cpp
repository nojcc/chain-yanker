#include "audio/streams.h"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <mutex>
#include <vector>

#include "ps2host/audio.h"

namespace Ps2Host {

struct SoundStream {
    int channels;
    int length;                 // how many samples a channel fit
    std::vector<short> samples; // a ring
    int start = 0;              // the next one to play
    int count = 0;
    bool isPaused = false;
    float volumes[2][2]; // for each channel, on the left and on the right
};

namespace {

// Held only to copy or mix, because the audio thread waits for it.
std::mutex lock;
std::vector<SoundStream*> streams;

} // namespace

SoundStream* OpenSoundStream(int channels, int length) {
    if (channels < 1 || channels > 2 || length < 1) {
        return nullptr;
    }
    SoundStream* stream = new SoundStream{channels, length, {}, 0, 0, false, {{1, 0}, {0, 1}}};
    stream->samples.resize(static_cast<size_t>(length) * channels);
    if (channels == 1) {
        stream->volumes[0][1] = 1;
    }
    const std::lock_guard guard(lock);
    streams.push_back(stream);
    return stream;
}

void CloseSoundStream(SoundStream* stream) {
    {
        const std::lock_guard guard(lock);
        streams.erase(std::remove(streams.begin(), streams.end(), stream), streams.end());
    }
    delete stream;
}

int WriteSoundStream(SoundStream* stream, const short* samples, int count) {
    const std::lock_guard guard(lock);
    count = std::clamp(count, 0, stream->length - stream->count);
    const int end = (stream->start + stream->count) % stream->length;
    const int first = std::min(count, stream->length - end);
    const int channels = stream->channels;
    std::copy_n(samples, first * channels, stream->samples.begin() + end * channels);
    std::copy_n(samples + first * channels, (count - first) * channels, stream->samples.begin());
    stream->count += count;
    return count;
}

int GetSoundStreamLength(SoundStream* stream) {
    const std::lock_guard guard(lock);
    return stream->count;
}

void ClearSoundStream(SoundStream* stream) {
    const std::lock_guard guard(lock);
    stream->count = 0;
}

void PauseSoundStream(SoundStream* stream, bool isPaused) {
    const std::lock_guard guard(lock);
    stream->isPaused = isPaused;
}

void SetSoundStreamVolume(SoundStream* stream, int channel, float left, float right) {
    const std::lock_guard guard(lock);
    if (channel >= 0 && channel < stream->channels) {
        stream->volumes[channel][0] = left;
        stream->volumes[channel][1] = right;
    }
}

void MixSoundStreams(short* samples) {
    float sums[kSoundBlockLength * 2];
    std::copy_n(samples, kSoundBlockLength * 2, sums);
    {
        const std::lock_guard guard(lock);
        for (SoundStream* stream : streams) {
            const int count = stream->isPaused ? 0 : std::min(stream->count, kSoundBlockLength);
            for (int i = 0; i < count; i++) {
                const short* from = &stream->samples[static_cast<size_t>(stream->start) * stream->channels];
                for (int channel = 0; channel < stream->channels; channel++) {
                    sums[i * 2] += from[channel] * stream->volumes[channel][0];
                    sums[i * 2 + 1] += from[channel] * stream->volumes[channel][1];
                }
                stream->start = (stream->start + 1) % stream->length;
            }
            stream->count -= count;
        }
    }
    for (int i = 0; i < kSoundBlockLength * 2; i++) {
        samples[i] = static_cast<short>(std::lround(std::clamp(sums[i], -32768.0f, 32767.0f)));
    }
}

} // namespace Ps2Host
