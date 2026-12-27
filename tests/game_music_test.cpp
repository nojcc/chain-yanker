// Plays music with the game's sound manager in a small made-up game: it's loaded, started,
// faded and stopped, and it comes back after a restart. The sound comes from the library's
// mixer, so that every sample can be checked.
#include <algorithm>
#include <cmath>
#include <cstring>
#include <functional>
#include <string>
#include <vector>

#include <SDL3/SDL_main.h>

#include "audio/mixer.h"
#include "copy/copy.h"
#include "game_memory.h"
#include "game_frame.h"
#include "made_up_sound.h"
#include "ps2host/audio.h"
#include "ps2host/time.h"

extern "C" {
#include "bindings/sound_layer.h"
#include "game/sound.h"
#include "godhand/gameWork.h"
}

constexpr int kLength = 40000, kLoopStart = 3200, kLoopEnd = 38000;

// The pieces of music: how loud each is, and which of the game's volumes it goes by.
struct Piece {
    std::vector<double> tones;
    int volume, kind;
};
static const std::vector<Piece> sPieces = {{{440, 554}, 100, 0}, {{330, 392}, 127, 1}, {{262, 294}, 90, 0}};
static std::vector<std::vector<short>> sSamples;

// 32 bytes for each piece, after 32 for the table itself. The last piece has two tracks, which the port can't play.
static Bytes MakeMusicTable() {
    const uint32_t count = static_cast<uint32_t>(sPieces.size()) + 1;
    Bytes table(32 + count * 32);
    Put32(&table, 0, count);
    Put32(&table, 4, 32);
    for (size_t i = 0; i < count; i++) {
        const Piece piece = i < sPieces.size() ? sPieces[i] : sPieces[0];
        unsigned char* entry = &table[32 + i * 32];
        entry[2] = static_cast<unsigned char>(i < sPieces.size() ? i : 0);
        entry[8] = Ps2Host::kSoundRate & 0xFF;
        entry[9] = Ps2Host::kSoundRate >> 8;
        entry[10] = i < sPieces.size() ? 1 : 2;
        entry[11] = static_cast<unsigned char>(piece.kind | 2 << 2);
        entry[12] = entry[13] = static_cast<unsigned char>(piece.volume);
    }
    return table;
}

static Bytes MakeMusic() {
    std::vector<Bytes> files;
    sSamples.clear();
    for (const Piece& piece : sPieces) {
        AdxOptions options;
        options.channels = 2;
        options.loopStart = kLoopStart;
        options.loopEnd = kLoopEnd;
        options.isScrambled = true;
        files.push_back(MakeAdx(MakeTones(piece.tones, kLength), options));
        sSamples.push_back(DecodeAdx(files.back(), MadeUpKey()));
    }
    return MakeAfs(files);
}

static void OpenGame(const std::vector<std::pair<std::string, Bytes>>& music) {
    std::vector<std::pair<std::string, Bytes>> files = {
        {StartupFile(2), Pattern(300, 1)},    {StartupFile(4), Bytes(400)},           {StartupFile(1), Pattern(500, 3)},
        {ObjectFile(0x100), Pattern(600, 4)}, {ObjectFile(kObject), Pattern(700, 5)}, {kFont, Pattern(100, 6)},
    };
    files.insert(files.end(), music.begin(), music.end());
    std::vector<std::pair<std::string, uint32_t>> list;
    std::vector<Bytes> contents;
    for (const auto& [name, data] : files) {
        list.push_back({name, static_cast<uint32_t>(data.size())});
        contents.push_back(data);
    }
    Save("_DATA.AFS", MakeAfs(contents));
    Save("GODHAND.FST", MakeListOf(list));
    // Nothing here looks at the picture, and a small one is drawn quickly.
    Save("SLUS_215.03", MakeGameProgram({ScreenSize(64, 32)}));
    std::string error;
    CHECK(Copy::OpenGame(sFolder.string(), &error));
    CHECK(Game_Start());
}

static void CloseGame() {
    Game_Stop();
    func_002CA040(&D_005FEE00);
    Copy::CloseGame();
}

// Runs the game, and returns what it sounds like: 1,600 samples of each side for a frame.
static std::vector<short> Run(int frames) {
    static int count;
    std::vector<short> samples;
    for (int i = 0; i < frames; i++, count++) {
        RunFrameWithoutRoom();
        for (int block = count * 25 / 4; block < (count + 1) * 25 / 4; block++) {
            short mixed[Ps2Host::kSoundBlockLength * 2] = {};
            Ps2Host::MixSound(mixed);
            samples.insert(samples.end(), std::begin(mixed), std::end(mixed));
        }
    }
    return samples;
}

static bool IsSilent(const std::vector<short>& samples) {
    return std::all_of(samples.begin(), samples.end(), [](short sample) { return sample == 0; });
}

static bool IsReady() {
    return cBgmData_IsReady(cSnd_GetBgmData(&D_005FEE00, 0));
}

static bool Load() {
    for (int i = 0; i < 60 && !IsReady(); i++) {
        CHECK(IsSilent(Run(1)));
    }
    return IsReady();
}

// How much of its loudest a piece is played with. The game has 90 of 127 for the first kind
// of volume and 127 for the second.
static double Gain(int piece) {
    const int volume =
        static_cast<int>(static_cast<float>(sPieces[piece].volume) * (sPieces[piece].kind ? 127 : 90) / 127);
    return std::pow(10, VolumeTable()[volume] / 200.0);
}

// Whether this is the piece from this sample on, as loud as it should be.
static bool IsPiece(const std::vector<short>& samples, int piece, int* at) {
    int wrong = 0;
    for (size_t i = 0; i < samples.size(); i += 2) {
        for (size_t side = 0; side < 2; side++) {
            wrong += std::abs(samples[i + side] - sSamples[piece][*at * 2 + side] * Gain(piece)) > 0.51;
        }
        *at = *at + 1 == kLoopEnd ? kLoopStart : *at + 1;
    }
    return wrong == 0;
}

static int Loudest(const std::vector<short>& samples) {
    int loudest = 0;
    for (const short sample : samples) {
        loudest = std::max(loudest, std::abs(sample));
    }
    return loudest;
}

static void TestPlay() {
    CHECK(Load());
    CHECK(cSnd_GetBgmData(&D_005FEE00, 0)->head->tblNum == sPieces.size() + 1);
    // It's ready, but waits.
    cSnd_BgmEventSet(&D_005FEE00, 0, 0, 0);
    cSndBgmNode* node = cSnd_FindBgmNode(&D_005FEE00, 0, 0);
    CHECK(node != nullptr);
    CHECK(IsSilent(Run(20)) && node->state == 5);
    cSnd_BgmEventStart(&D_005FEE00, 0, 0, 0);
    CHECK(cSnd_FindBgmNode(&D_005FEE00, 0, 0) == node);
    int at = 0;
    CHECK(IsPiece(Run(60), 0, &at)); // 96,000 samples: past the end of the loop twice

    // Another piece takes over from it.
    cSnd_BgmEventStart(&D_005FEE00, 1, 0, 0);
    Run(20);
    CHECK(node->state == 0 && cSnd_FindBgmNode(&D_005FEE00, 0, 0) == nullptr);
    at = 32000;
    CHECK(IsPiece(Run(30), 1, &at));

    // A fade takes the frames that it's asked to.
    const int loud = Loudest(Run(2));
    cSnd_BgmEventFade(&D_005FEE00, 1, 30, 0.0f, -1.0f);
    int last = loud;
    for (int i = 0; i < 5; i++) {
        const int now = Loudest(Run(5));
        CHECK(now > 0 && now < last);
        last = now;
    }
    Run(10);
    CHECK(IsSilent(Run(10)) && D_005FEE00.bgmHead == nullptr);

    // The two that can't be played don't leave anything behind.
    cSnd_BgmEventStart(&D_005FEE00, static_cast<int>(sPieces.size()), 0, 0);
    CHECK(IsSilent(Run(10)));
    cSnd_BgmEventStop(&D_005FEE00, 0);
}

// The game's music gets quieter under a menu.
static void TestMenu() {
    cSnd_BgmEventStart(&D_005FEE00, 1, 0, 0);
    Run(30);
    const int loud = Loudest(Run(10));
    D_007474A0.flags5E4 |= 0x8000000;
    Run(20);
    const int quiet = Loudest(Run(10));
    // 0.45 of the volume of 127 is 57.
    const double expected = loud / Gain(1) * std::pow(10, VolumeTable()[57] / 200.0);
    CHECK(std::abs(quiet - expected) < 0.02 * loud);
    D_007474A0.flags5E4 &= ~0x8000000;
    Run(20);
    CHECK(std::abs(Loudest(Run(10)) - loud) < 0.02 * loud);
}

// A track's level goes up or down by 0.1 in a frame. The PS2 cuts off what doesn't fit in a number, so after ten of
// these a level that started at 0 is just under 1, which takes another frame.
static void TestLevel() {
    enum { LEVEL_AT = 0x2C };
    cSndBgmNode* node = D_005FEE00.bgmHead;
    CHECK(node != nullptr);
    float level = -1;
    const auto countFrames = [&](float from, float to) {
        SetSequenceBlendWeight_3739A0(node, 1, from);
        SetSequenceBlendWeight_3739A0(node, 0, to);
        int frames = 0;
        for (; frames < 20 && level != to; frames++) {
            func_00372CB0(node);
            std::memcpy(&level, reinterpret_cast<const char*>(node) + LEVEL_AT, sizeof(level));
        }
        return frames;
    };
    CHECK(countFrames(0, 1) == 11);
    CHECK(countFrames(1, 0.55f) == 5);
    CHECK(countFrames(0.55f, 1) == 5);
}

// A restart stops the music and loads the table again.
static void TestRestart() {
    CHECK(!IsSilent(Run(2)));
    D_007474A0.flags |= 0x8000;
    Run(2);
    CHECK(D_005FEE00.bgmHead == nullptr);
    CHECK(Load());
    cSnd_BgmEventStart(&D_005FEE00, 2, 0, 0);
    int at = 0;
    CHECK(IsPiece(Run(40), 2, &at));
}

int main(int, char**) {
    if (!StartPs2()) {
        return 1;
    }
    Ps2Host::SkipWaits(true);
    MakeFolder();
    const Bytes table = MakeMusicTable(), music = MakeMusic();
    OpenGame({{MusicTableFile(0), table}, {MusicFile(0), music}});
    TestPlay();
    TestMenu();
    TestLevel();
    TestRestart();
    CloseGame();

    // Without music, and with some that can't be used, the game goes on.
    const std::vector<std::vector<std::pair<std::string, Bytes>>> games = {
        {}, {{MusicTableFile(0), table}}, {{MusicTableFile(0), table}, {MusicFile(0), Pattern(100, 1)}}};
    for (const auto& files : games) {
        OpenGame(files);
        CHECK(IsSilent(Run(60)) && !IsReady());
        cSnd_BgmEventSet(&D_005FEE00, 0, 0, 0);
        cSnd_BgmEventStart(&D_005FEE00, 0, 0, 0);
        CHECK(IsSilent(Run(10)));
        CHECK(Ps2_ThreadCount() > 0);
        CloseGame();
    }
    return Finish();
}
