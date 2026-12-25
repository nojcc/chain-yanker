#include "ps2host/audio.h"

#include <atomic>
#include <cmath>
#include <vector>

#include <SDL3/SDL.h>

#include "audio/streams.h"
#include "ps2host/video.h"
#include "test.h"

using namespace Ps2Host;

static void Count(short* samples, void* count) {
    for (int i = 0; i < kSoundBlockLength * 2; i++) {
        CHECK(samples[i] == 0);
        samples[i] = 1;
    }
    ++*static_cast<std::atomic<int>*>(count);
}

static void WaitFor(const std::atomic<int>& count, int wanted) {
    for (int i = 0; i < 1000 && count < wanted; i++) {
        SDL_Delay(5);
    }
    CHECK(count >= wanted);
}

static void TestBlocks() {
    std::atomic<int> count = 0;
    RunHeadless();
    CHECK(OpenSound());
    SetSoundSource(Count, &count);
    WaitFor(count, 10);
    CloseSound();
    const int last = count;
    SDL_Delay(50);
    CHECK(count == last);
    SetSoundSource(nullptr, nullptr);
    SDL_Quit();
}

static void TestReplace() {
    std::atomic<int> first = 0, second = 0;
    RunHeadless();
    CHECK(OpenSound());
    SetSoundSource(Count, &first);
    WaitFor(first, 1);
    SetSoundSource(Count, &second);
    const int last = first;
    WaitFor(second, 3);
    CHECK(first == last);
    SetSoundSource(nullptr, nullptr);
    CloseSound();
    SDL_Quit();
}

// One block of what the streams play.
struct Block {
    short samples[kSoundBlockLength * 2] = {};
    Block() {
        MixSoundStreams(samples);
    }
    int Left(int i) const {
        return samples[i * 2];
    }
    int Right(int i) const {
        return samples[i * 2 + 1];
    }
};

// A tone of 440 Hz.
static short Tone(int i) {
    return static_cast<short>(std::lround(12000 * std::sin(6.283185307179586 * 440 * i / kSoundRate)));
}

static void TestStreams() {
    CHECK(!OpenSoundStream(0, 100));
    CHECK(!OpenSoundStream(3, 100));
    CHECK(!OpenSoundStream(1, 0));
    // The length isn't a multiple of a block, so the samples go around the end of the ring.
    SoundStream* stream = OpenSoundStream(2, 700);
    int written = 0;
    const auto write = [&](int count) {
        std::vector<short> samples;
        for (int i = written; i < written + count; i++) {
            samples.push_back(Tone(i));
            samples.push_back(static_cast<short>(-Tone(i + 50)));
        }
        const int taken = WriteSoundStream(stream, samples.data(), count);
        written += taken;
        return taken;
    };
    CHECK(write(500) == 500);
    CHECK(write(500) == 200);
    CHECK(write(1) == 0);
    for (int block = 0; block < 20; block++) {
        const Block played;
        for (int i = 0; i < kSoundBlockLength; i++) {
            const int at = block * kSoundBlockLength + i;
            CHECK(played.Left(i) == Tone(at) && played.Right(i) == -Tone(at + 50));
        }
        CHECK(GetSoundStreamLength(stream) == 700 - kSoundBlockLength);
        CHECK(write(700) == kSoundBlockLength);
    }
    // It's silent while it's paused, and goes on where it was.
    PauseSoundStream(stream, true);
    CHECK(Block().Left(1) == 0 && GetSoundStreamLength(stream) == 700);
    PauseSoundStream(stream, false);
    CHECK(Block().Left(1) == Tone(20 * kSoundBlockLength + 1));
    // It's silent after its last sample.
    CHECK(Block().Left(1) == Tone(21 * kSoundBlockLength + 1));
    const Block last;
    CHECK(last.Right(187) == -Tone(22 * kSoundBlockLength + 187 + 50) && last.Left(188) == 0 && last.Right(188) == 0);
    CHECK(GetSoundStreamLength(stream) == 0);
    CHECK(write(300) == 300);
    ClearSoundStream(stream);
    CHECK(Block().Left(1) == 0);
    CloseSoundStream(stream);
}

static void TestMix() {
    SoundStream* first = OpenSoundStream(1, 512);
    SoundStream* second = OpenSoundStream(2, 512);
    const std::vector<short> loud(512, 20000), quiet(1024, -300);
    CHECK(WriteSoundStream(first, loud.data(), 512) == 512);
    CHECK(WriteSoundStream(second, quiet.data(), 512) == 512);
    // They're added to what is there, and what is too loud is cut off.
    short samples[kSoundBlockLength * 2] = {5, 15000, -32768};
    MixSoundStreams(samples);
    CHECK(samples[0] == 19705 && samples[1] == 32767 && samples[2] == -13068 && samples[3] == 19700);
    CloseSoundStream(first);
    CHECK(Block().Left(0) == -300);
    CloseSoundStream(second);
}

static void TestVolume() {
    SoundStream* stream = OpenSoundStream(2, 256);
    std::vector<short> samples;
    for (int i = 0; i < 256; i++) {
        samples.push_back(1000);
        samples.push_back(-400);
    }
    const auto play = [&] {
        CHECK(WriteSoundStream(stream, samples.data(), 256) == 256);
        return Block();
    };
    SetSoundStreamVolume(stream, 0, 0.5f, 0.25f);
    const Block both = play();
    CHECK(both.Left(9) == 500 && both.Right(9) == 250 - 400);
    SetSoundStreamVolume(stream, 1, 0.75f, 0);
    const Block crossed = play();
    CHECK(crossed.Left(9) == 500 - 300 && crossed.Right(9) == 250);
    SetSoundStreamVolume(stream, 0, 0, 0);
    SetSoundStreamVolume(stream, 1, 0, 0);
    SetSoundStreamVolume(stream, 2, 1, 1); // there is no such channel
    CHECK(play().Left(9) == 0);
    CloseSoundStream(stream);
}

// The device takes the samples at about their rate.
static void TestDevice() {
    RunHeadless();
    SoundStream* stream = OpenSoundStream(1, kSoundRate);
    const std::vector<short> samples(kSoundRate, 100);
    CHECK(WriteSoundStream(stream, samples.data(), kSoundRate) == kSoundRate);
    SDL_Delay(20);
    CHECK(GetSoundStreamLength(stream) == kSoundRate);
    CHECK(OpenSound());
    const Uint64 start = SDL_GetTicks();
    while (GetSoundStreamLength(stream) > kSoundRate / 2 && SDL_GetTicks() - start < 20000) {
        SDL_Delay(5);
    }
    CHECK(GetSoundStreamLength(stream) <= kSoundRate / 2);
    CHECK(SDL_GetTicks() - start >= 300);
    CloseSoundStream(stream);
    CloseSound();
    SDL_Quit();
}

int main(int argc, char** argv) {
    const TestCase cases[] = {{"blocks", TestBlocks}, {"replace", TestReplace}, {"streams", TestStreams},
                              {"mix", TestMix},       {"volume", TestVolume},   {"device", TestDevice}};
    return RunCase(cases, argc, argv);
}
