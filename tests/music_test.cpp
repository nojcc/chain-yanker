// Checks the player for music, on computed tones in a small made-up game. It takes the sound
// from the library's mixer, so that every sample can be checked and nothing has to wait.
#include <string>
#include <vector>

#include <SDL3/SDL_main.h>

#include "audio/streams.h"
#include "bindings/cri.h"
#include "bindings/music.h"
#include "copy/copy.h"
#include "made_up_sound.h"
#include "ps2host/audio.h"

constexpr int kPartition = 0x80;
constexpr int kStatusStopped = 0, kStatusStarting = 1, kStatusPlaying = 3, kStatusFinished = 5, kStatusFailed = 6;

// The tones of the files. The first one repeats, and its loop ends inside a block.
constexpr int kLoopStart = 6400, kLoopEnd = 90001;
static std::vector<short> sLoop, sOnce;

static void MakeGame() {
    AdxOptions loop;
    loop.channels = 2;
    loop.loopStart = kLoopStart;
    loop.loopEnd = kLoopEnd;
    loop.isScrambled = true;
    AdxOptions once;
    once.isScrambled = true;
    const Bytes loopFile = MakeAdx(MakeTones({440, 660}, 95000), loop);
    const Bytes onceFile = MakeAdx(MakeTones({523}, 3000), once);
    sLoop = DecodeAdx(loopFile, MadeUpKey());
    sOnce = DecodeAdx(onceFile, MadeUpKey());
    Bytes otherRate = onceFile, tooShort = onceFile;
    PutBig(&otherRate, 8, 22050, 4);
    PutBig(&tooShort, 12, 4000, 4);
    Save("music.afs", MakeAfs({loopFile, onceFile, Pattern(100, 1), otherRate, tooShort}));
}

// Plays blocks of sound, and goes on with the music after each few, as the game does.
static std::vector<short> Play(int blocks) {
    std::vector<short> samples;
    for (int i = 0; i < blocks; i++) {
        if (i % 6 == 0) {
            Forward33F690_325DD8(0);
        }
        short block[Ps2Host::kSoundBlockLength * 2] = {};
        Ps2Host::MixSoundStreams(block);
        samples.insert(samples.end(), std::begin(block), std::end(block));
    }
    return samples;
}

static bool IsSilent(const std::vector<short>& samples) {
    return std::all_of(samples.begin(), samples.end(), [](short sample) { return sample == 0; });
}

static void TestLoop() {
    const int music = func_00329438(2, nullptr, 0);
    CHECK(music > 0 && GuardedCall_00329FD0_329F98(music) == kStatusStopped);
    func_0032BB48(music, kPartition, 0);
    CHECK(GuardedCall_00329FD0_329F98(music) == kStatusStarting);
    const std::vector<short> played = Play(1200); // 307,200 samples: the loop ends three times
    CHECK(GuardedCall_00329FD0_329F98(music) == kStatusPlaying);
    int at = 0, wrong = 0;
    for (size_t i = 0; i < played.size(); i += 2) {
        wrong += played[i] != sLoop[at * 2] || played[i + 1] != sLoop[at * 2 + 1];
        at = at + 1 == kLoopEnd ? kLoopStart : at + 1;
    }
    CHECK(wrong == 0);
    ADXT_Stop(music);
    CHECK(GuardedCall_00329FD0_329F98(music) == kStatusStopped && IsSilent(Play(10)));

    // Without the loop, it plays to the end of the file.
    func_0032B188(music, 0);
    func_0032BB48(music, kPartition, 0);
    const std::vector<short> whole = Play(95000 / 256 + 7);
    CHECK(std::equal(sLoop.begin(), sLoop.end(), whole.begin()));
    CHECK(GuardedCall_00329FD0_329F98(music) == kStatusFinished);
    ADXT_Destroy(music);
}

static void TestOnce() {
    const int music = func_003297A8(nullptr, 0);
    // The game pauses first, and lets go when it wants the music.
    func_0032B300(music, 1);
    func_0032BB48(music, kPartition, 1);
    CHECK(IsSilent(Play(20)) && GuardedCall_00329FD0_329F98(music) == kStatusPlaying);
    func_0032B300(music, 0);
    const std::vector<short> played = Play(18);
    int wrong = 0;
    for (size_t i = 0; i < sOnce.size(); i++) {
        wrong += played[i * 2] != sOnce[i] || played[i * 2 + 1] != sOnce[i]; // on both sides
    }
    CHECK(wrong == 0);
    CHECK(GuardedCall_00329FD0_329F98(music) == kStatusFinished);

    // 6.02 dB less is half as loud, and 20 dB a tenth.
    for (const auto& [volume, factor] : {std::pair{-60, 0.501187}, {-200, 0.1}, {-999, 0.00001}, {50, 1.0}}) {
        ADXT_SetOutVol(music, volume);
        func_0032BB48(music, kPartition, 1);
        const std::vector<short> quiet = Play(1);
        for (int i = 0; i < 256; i++) {
            CHECK(std::abs(quiet[i * 2] - sOnce[i] * factor) <= 0.51);
        }
    }
    ADXT_Destroy(music);
    CHECK(IsSilent(Play(1)));
}

static void TestErrors() {
    const int music = func_00329438(1, nullptr, 0);
    const auto fails = [&](int partition, int file) {
        func_0032BB48(music, partition, file);
        Play(20);
        return GuardedCall_00329FD0_329F98(music) == kStatusFailed;
    };
    CHECK(fails(kPartition, 9));     // no such file
    CHECK(fails(kPartition + 1, 0)); // or partition
    CHECK(fails(kPartition, 0));     // two channels
    CHECK(fails(kPartition, 2));     // not ADX
    CHECK(fails(kPartition, 3));     // another rate
    CHECK(fails(kPartition, 4));     // it ends before it should
    func_0032BB48(music, kPartition, 1);
    Play(1);
    CHECK(GuardedCall_00329FD0_329F98(music) == kStatusPlaying);
    ADXT_Destroy(music);
    CHECK(GuardedCall_00329FD0_329F98(music) == -1);
    ADXT_Destroy(music);
    ADXT_Stop(0);
    ADXT_SetOutVol(99, 0);

    std::vector<int> all;
    for (int i = 0; i < 16; i++) {
        all.push_back(func_00329438(2, nullptr, 0));
        CHECK(all.back() > 0);
    }
    CHECK(func_00329438(2, nullptr, 0) == 0);
    for (const int each : all) {
        ADXT_Destroy(each);
    }
}

int main(int, char**) {
    MakeFolder();
    MakeGame();
    const std::vector<short> table = KeyTable();
    Bytes bytes(table.size() * 2);
    std::memcpy(bytes.data(), table.data(), bytes.size());
    Save("_DATA.AFS", MakeAfs({}));
    Save("GODHAND.FST", MakeListOf({}));
    Save("SLUS_215.03", MakeProgram({{0x00456080, bytes}}));
    std::string error;
    CHECK(Copy::OpenGame(sFolder.string(), &error));
    CHECK(func_00322AF8(kPartition, "music.afs", nullptr, nullptr) == 0);
    func_0032BAF0(kKeyWord);
    TestLoop();
    TestOnce();
    TestErrors();
    Copy::CloseGame();
    return Finish();
}
