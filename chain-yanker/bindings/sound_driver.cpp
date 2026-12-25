// The sound driver, which the PS2 runs on its I/O processor, as far as effects go. Each frame it
// gets an order for each voice. It looks up the sample, gives the voice its pitch, its volumes and
// its envelope, and answers when the sound has ended.
//
// The original driver also streams sounds from the disc and sets up reverb. No effect of the game
// uses its reverb.
#include "bindings/sound_driver.h"

#include <algorithm>
#include <cmath>
#include <cstring>

#include <SDL3/SDL_log.h>

#include "godhand/seqNode.h"
#include "ps2host/audio.h"

namespace {

// The flags of an order and of an answer
enum Flags {
    kUsed = 0x1,
    kStarted = 0x2,
    kStopped = 0x10,
    kCutOff = 0x20, // end at once, rather than as the envelope says
    kEnded = 0x80,  // only in an answer
};

enum { kEffect = 1 }; // the kind of voice that plays a bank's sample

// An entry of a bank's table of samples
struct Sample {
    uint32_t offset; // from the bank's first sample
    int32_t rate;    // samples a second
    uint16_t attackDecaySustain, sustainRelease;
    uint32_t unused;
};
static_assert(sizeof(Sample) == 16);

struct Bank {
    unsigned int table;
    int samples;
};

struct Voice {
    unsigned short flags;
    int owner;
    int rate;
    unsigned short pitch, left, right;
};

Bank banks[SOUND_BANK_NUM];
Voice voices[SOUND_VOICE_NUM];

} // namespace

// The pitch is in steps of 1/128 of a semitone from the sample's own.
static int GetPitch(int rate, unsigned short pitch) {
    const double ratio = std::exp2(static_cast<short>(pitch) / (128.0 * 12));
    const double result = std::floor(std::round(ratio * 0x1000) * rate / Ps2Host::kSoundRate);
    return static_cast<int>(std::clamp(result, 0.0, double(0x3FFF)));
}

// The sound processor takes a volume as 15 bits with a sign.
static int GetVolume(unsigned short volume) {
    const int value = volume & 0x7FFF;
    return value >= 0x4000 ? value - 0x8000 : value;
}

static bool FindSample(const SndVoiceOut& order, Sample* sample, int* address) {
    const short number = static_cast<short>(order.h10);
    if (order.b3 != kEffect || order.hC >= SOUND_BANK_NUM || number < 0 || banks[order.hC].table == 0) {
        return false;
    }
    const Bank& bank = banks[order.hC];
    const void* entry = Iop_Memory(bank.table + number * sizeof(Sample), sizeof(Sample));
    if (entry == nullptr) {
        return false;
    }
    std::memcpy(sample, entry, sizeof(*sample));
    if (sample->rate <= 0 || sample->offset >= static_cast<uint32_t>(Ps2Host::kSoundMemorySize - bank.samples)) {
        return false;
    }
    *address = bank.samples + static_cast<int>(sample->offset);
    return true;
}

static void SetVolumes(int number, const SndVoiceOut& order) {
    voices[number].left = order.h1A;
    voices[number].right = order.h1C;
    Ps2Host::SetVoiceVolume(number, GetVolume(order.h1A), GetVolume(order.h1C));
}

static void SetPitch(int number, const SndVoiceOut& order) {
    voices[number].pitch = order.h18;
    Ps2Host::SetVoicePitch(number, GetPitch(voices[number].rate, order.h18));
}

static void Start(int number, const SndVoiceOut& order) {
    Voice& voice = voices[number];
    Sample sample;
    int address;
    voice.owner = order.w4;
    voice.flags = kUsed;
    if (!FindSample(order, &sample, &address)) {
        SDL_LogWarn(SDL_LOG_CATEGORY_AUDIO, "Bank %d has no sample %d", order.hC, order.h10);
        voice.flags |= kStopped; // so that the game takes it as ended
        return;
    }
    voice.rate = sample.rate;
    SetPitch(number, order);
    SetVolumes(number, order);
    Ps2Host::SetVoiceEnvelope(number, sample.attackDecaySustain, sample.sustainRelease);
    Ps2Host::StartVoice(number, address);
    voice.flags |= kStarted;
}

static void Follow(int number, const SndVoiceOut& order) {
    Voice& voice = voices[number];
    if (order.flags == 0) {
        voice = {};
        return;
    }
    if (order.w4 != voice.owner || voice.flags == 0) {
        voice = {};
        voice.owner = order.w4;
        voice.flags = kUsed;
    }
    if ((order.flags & kStarted) && !(voice.flags & (kStarted | kStopped))) {
        Start(number, order);
    }
    if (voice.flags & kStarted) {
        if (order.h1A != voice.left || order.h1C != voice.right) {
            SetVolumes(number, order);
        }
        if (order.h18 != voice.pitch) {
            SetPitch(number, order);
        }
        if ((order.flags & kCutOff) && !(voice.flags & kCutOff)) {
            Ps2Host::SetVoiceEnvelope(number, 0x00FF, 0x5FC0);
        }
        if ((order.flags & kStopped) && !(voice.flags & kStopped)) {
            Ps2Host::StopVoice(number);
        }
    }
    voice.flags |= order.flags & (kCutOff | kStopped);
}

int SoundMemory_Write(int address, const void* data, int size) {
    return Ps2Host::WriteSoundMemory(address, data, size);
}

void SoundDriver_Reset() {
    for (int i = 0; i < SOUND_VOICE_NUM; i++) {
        Ps2Host::SetVoiceEnvelope(i, 0x00FF, 0x5FC0);
        Ps2Host::StopVoice(i);
        voices[i] = {};
    }
    std::fill(std::begin(banks), std::end(banks), Bank{});
}

void SoundDriver_SetBank(int bank, unsigned int table, int samples) {
    if (bank < 0 || bank >= SOUND_BANK_NUM || samples < 0 || samples >= Ps2Host::kSoundMemorySize) {
        SDL_LogError(SDL_LOG_CATEGORY_AUDIO, "Sound bank %d can't be at %#x and %#x", bank, table, samples);
        return;
    }
    banks[bank] = {table, samples};
}

void SoundDriver_Run(const SndVoiceOut* orders, SoundVoiceStatus* status) {
    for (int i = 0; i < SOUND_VOICE_NUM; i++) {
        Follow(i, orders[i]);
        const Voice& voice = voices[i];
        const bool hasEnded = (voice.flags & kStarted) ? !Ps2Host::IsVoicePlaying(i) : (voice.flags & kStopped) != 0;
        status[i].flags = static_cast<unsigned short>(voice.flags | (hasEnded ? kEnded : 0));
        status[i].owner = voice.owner;
    }
}
