// The sound driver, which the PS2 runs on its I/O processor, as far as effects go. It decodes the
// samples of a bank. Then it gets an order for each voice in each frame, plays the sample at the
// pitch and the volumes that the order says, and answers when the sound has ended.
//
// The original driver also streams sounds from the disc and sets up reverb. No effect of the game
// uses its reverb.
#include "bindings/sound_driver.h"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <map>
#include <memory>
#include <vector>

#include <SDL3/SDL_log.h>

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
struct Entry {
    uint32_t offset; // from the bank's first sample
    int32_t rate;    // samples a second
    uint16_t attackDecaySustain, sustainRelease;
    uint32_t unused;
};
static_assert(sizeof(Entry) == 16);

struct Sample {
    std::shared_ptr<const Ps2Host::Sound> sound; // null if the entry is empty
    int rate;
    Ps2Host::Envelope envelope;
};

struct Bank {
    int address; // of its samples
    std::vector<Sample> samples;
};

struct Voice {
    unsigned short flags;
    int owner;
    int rate;
    unsigned short pitch, left, right;
};

using Bytes = std::vector<unsigned char>;

// What the game has copied: tables of samples by their number, and samples by their address until
// they're decoded
std::map<int, Bytes> tables, copies;

Bank banks[SOUND_BANK_NUM];
Voice voices[SOUND_VOICE_NUM];

// One that is at its loudest until the voice is stopped, and silent two samples later
const Ps2Host::Slope kUp = {Ps2Host::kSoundRate / 2.0, false}, kDown = {-kUp.speed, false}, kStill = {0, false};
const Ps2Host::Envelope kFlat = {kUp, kDown, 1, kStill, kDown};

} // namespace

int SoundDriver_OpenTable(int size) {
    static int sLast;
    if (size <= 0) {
        return 0;
    }
    tables[++sLast].resize(static_cast<size_t>(size));
    return sLast;
}

int SoundDriver_CloseTable(int table) {
    return tables.erase(table) == 1 ? 0 : -1;
}

int SoundDriver_WriteTable(int table, const void* data, int size) {
    const auto found = tables.find(table);
    if (found == tables.end() || size < 0 || static_cast<size_t>(size) > found->second.size()) {
        return 0;
    }
    std::memcpy(found->second.data(), data, static_cast<size_t>(size));
    return 1;
}

void SoundDriver_WriteSamples(int address, const void* data, int size) {
    const auto* bytes = static_cast<const unsigned char*>(data);
    copies[address].assign(bytes, bytes + std::max(size, 0));
}

static std::vector<Sample> Decode(const Bytes& table, const Bytes& data) {
    std::vector<Sample> samples;
    std::map<uint32_t, std::shared_ptr<const Ps2Host::Sound>> sounds; // several entries can have the same
    for (size_t place = 0; place + sizeof(Entry) <= table.size(); place += sizeof(Entry)) {
        Entry entry;
        std::memcpy(&entry, &table[place], sizeof(entry));
        Sample sample = {nullptr, entry.rate, Ps2Host::ReadEnvelope(entry.attackDecaySustain, entry.sustainRelease)};
        if (entry.rate > 0 && entry.offset < data.size()) {
            const auto [sound, isNew] = sounds.try_emplace(entry.offset);
            if (isNew) {
                const int size = static_cast<int>(data.size() - entry.offset);
                sound->second = {Ps2Host::DecodeSound(&data[entry.offset], size), Ps2Host::FreeSound};
            }
            sample.sound = sound->second;
        }
        samples.push_back(sample);
    }
    return samples;
}

void SoundDriver_SetBank(int bank, int table, int address) {
    const auto entries = tables.find(table), data = copies.find(address);
    if (bank < 0 || bank >= SOUND_BANK_NUM || entries == tables.end()) {
        SDL_LogError(SDL_LOG_CATEGORY_AUDIO, "Sound bank %d has no table %d", bank, table);
    } else if (data != copies.end()) {
        banks[bank] = {address, Decode(entries->second, data->second)};
        copies.erase(data);
    } else if (banks[bank].address != address) { // the game can set the same one again
        SDL_LogError(SDL_LOG_CATEGORY_AUDIO, "Sound bank %d has no samples at %#x", bank, address);
    }
}

// The pitch is in steps of 1/128 of a semitone from the sample's own. The PS2's driver rounds the
// ratio, and then the rate to a number of 0x1000ths of the sound processor's.
static double GetRate(int rate, unsigned short pitch) {
    const double ratio = std::exp2(static_cast<short>(pitch) / (128.0 * 12));
    const double steps = std::floor(std::round(ratio * 0x1000) * rate / Ps2Host::kSoundRate);
    return std::clamp(steps, 0.0, double(0x3FFF)) / 0x1000 * Ps2Host::kSoundRate;
}

// An order has a volume as 15 bits with a sign.
static float GetVolume(unsigned short volume) {
    const int value = volume & 0x7FFF;
    return static_cast<float>(value >= 0x4000 ? value - 0x8000 : value) / 0x4000;
}

static const Sample* FindSample(const SoundVoiceOrder& order) {
    const short number = static_cast<short>(order.sample);
    if (order.kind != kEffect || order.bank >= SOUND_BANK_NUM || number < 0) {
        return nullptr;
    }
    const std::vector<Sample>& samples = banks[order.bank].samples;
    const size_t index = static_cast<size_t>(number);
    return index < samples.size() && samples[index].sound ? &samples[index] : nullptr;
}

static void SetVolumes(int number, const SoundVoiceOrder& order) {
    voices[number].left = order.left;
    voices[number].right = order.right;
    Ps2Host::SetVoiceVolume(number, GetVolume(order.left), GetVolume(order.right));
}

static void SetPitch(int number, const SoundVoiceOrder& order) {
    voices[number].pitch = order.pitch;
    Ps2Host::SetVoiceRate(number, GetRate(voices[number].rate, order.pitch));
}

static void Start(int number, const SoundVoiceOrder& order) {
    Voice& voice = voices[number];
    const Sample* sample = FindSample(order);
    voice.owner = order.owner;
    voice.flags = kUsed;
    if (!sample) {
        SDL_LogWarn(SDL_LOG_CATEGORY_AUDIO, "Bank %d has no sample %d", order.bank, order.sample);
        voice.flags |= kStopped; // so that the game takes it as ended
        return;
    }
    voice.rate = sample->rate;
    SetPitch(number, order);
    SetVolumes(number, order);
    Ps2Host::SetVoiceEnvelope(number, sample->envelope);
    Ps2Host::StartVoice(number, sample->sound.get());
    voice.flags |= kStarted;
}

static void Follow(int number, const SoundVoiceOrder& order) {
    Voice& voice = voices[number];
    if (order.flags == 0) {
        voice = {};
        return;
    }
    if (order.owner != voice.owner || voice.flags == 0) {
        voice = {};
        voice.owner = order.owner;
        voice.flags = kUsed;
    }
    if ((order.flags & kStarted) && !(voice.flags & (kStarted | kStopped))) {
        Start(number, order);
    }
    if (voice.flags & kStarted) {
        if (order.left != voice.left || order.right != voice.right) {
            SetVolumes(number, order);
        }
        if (order.pitch != voice.pitch) {
            SetPitch(number, order);
        }
        if ((order.flags & kCutOff) && !(voice.flags & kCutOff)) {
            Ps2Host::SetVoiceEnvelope(number, kFlat);
        }
        if ((order.flags & kStopped) && !(voice.flags & kStopped)) {
            Ps2Host::StopVoice(number);
        }
    }
    voice.flags |= order.flags & (kCutOff | kStopped);
}

void SoundDriver_Reset() {
    for (int i = 0; i < SOUND_VOICE_NUM; i++) {
        Ps2Host::SetVoiceEnvelope(i, kFlat);
        Ps2Host::StopVoice(i);
        voices[i] = {};
    }
    std::fill(std::begin(banks), std::end(banks), Bank{});
}

void SoundDriver_Run(const SoundVoiceOrder* orders, SoundVoiceStatus* status) {
    for (int i = 0; i < SOUND_VOICE_NUM; i++) {
        Follow(i, orders[i]);
        const Voice& voice = voices[i];
        const bool hasEnded = (voice.flags & kStarted) ? !Ps2Host::IsVoicePlaying(i) : (voice.flags & kStopped) != 0;
        status[i].flags = static_cast<unsigned short>(voice.flags | (hasEnded ? kEnded : 0));
        status[i].owner = voice.owner;
    }
}
