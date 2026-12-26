// Plays the movies of a small made-up game with the game's own code: the one at the start, which Start can end, and any
// other in its place. The sound comes from the library's mixer, so that every sample can be checked.
//
// With "same", it compares every frame that a graphics card and the processor draw instead.
#include <algorithm>
#include <array>
#include <cmath>
#include <string>
#include <vector>

#include <SDL3/SDL_main.h>

#include "audio/mixer.h"
#include "copy/copy.h"
#include "game_memory.h"
#include "game/game.h"
#include "game/pad.h"
#include "graphics/graphics_card.h"
#include "graphics/memory.h"
#include "graphics/renderer.h"
#include "made_up_movie.h"
#include "ps2host/audio.h"
#include "ps2host/input.h"
#include "ps2host/mpeg.h"
#include "ps2host/time.h"
#include "ps2host/video.h"
#include "test_device.h"
#include "virtual_gamepad.h"

extern "C" {
#include "bindings/movies.h"
#include "game/movie.h"
#include "godhand/cTaskManager.h"
#include "godhand/cTaskWork.h"
#include "godhand/gameWork.h"
#include "godhand/gsPacket.h"
#include "godhand/heapArena.h"
void SdeSystemOutModeSet(int mode);
}

constexpr int kFirstWidth = 640, kOtherWidth = 512, kHeight = 448, kBlock = 16; // of the movies
constexpr int kPictures = 40;                                                   // in the movie at the start
constexpr int kFirstToSkip = 31;                                                // counted from 0
constexpr unsigned int kRestartFlag = 0x8000, kLocked = 0xFD800000;
constexpr int kStartBit = 23;

static SDL_Joystick* sGamepad;
static std::vector<short> sSound;   // of the movie at the start
static int sScreen[2] = {512, 448}; // the size of the screen

static Bytes MakeFirstMovie() {
    AdxOptions options;
    options.channels = 2;
    const Bytes sound = MakeAdx(MakeTones({440, 660}, kPictures * 1600), options);
    sSound = DecodeAdx(sound, AdxKey());
    return MakeMovie(MakeMovieVideo(kFirstWidth, kHeight, kPictures), sound);
}

// The other movies are smaller, and each has a picture more than the one before it.
static int CountPictures(int file) {
    return file == 0 ? kPictures : 2 + file;
}

static const std::vector<Bytes>& Movies() {
    static std::vector<Bytes> movies;
    if (movies.empty()) {
        movies.push_back(MakeFirstMovie());
        for (int i = 1; i < 6; i++) {
            movies.push_back(MakeMovie(MakeMovieVideo(kOtherWidth, kHeight, CountPictures(i)), {}));
        }
    }
    return movies;
}

// Without a first movie, or with this instead of it.
enum First { kWhole, kNone, kBroken };

static void OpenGame(First first = kWhole) {
    std::vector<std::pair<std::string, Bytes>> files = {
        {StartupFile(2), Pattern(300, 1)},    {StartupFile(4), Bytes(400)},           {StartupFile(1), Pattern(500, 3)},
        {ObjectFile(0x100), Pattern(600, 4)}, {ObjectFile(kObject), Pattern(700, 5)}, {kFont, Pattern(100, 6)},
    };
    for (int i = first == kNone ? 1 : 0; i < 6; i++) {
        files.push_back(
            {MovieFile(i), i == 0 && first == kBroken ? Pattern(5000, 7) : Movies()[static_cast<size_t>(i)]});
    }
    std::vector<std::pair<std::string, uint32_t>> list;
    std::vector<Bytes> contents;
    for (const auto& [name, data] : files) {
        list.push_back({name, static_cast<uint32_t>(data.size())});
        contents.push_back(data);
    }
    std::vector<uint32_t> buttons = PadTable(false);
    buttons[kStartBit] = HELD_START;
    Save("_DATA.AFS", MakeAfs(contents));
    Save("GODHAND.FST", MakeListOf(list));
    Save("SLUS_215.03", MakeGameProgram({{0x003C3E50, Words(buttons)}, ScreenSize(sScreen[0], sScreen[1])}));
    std::string error;
    CHECK(Copy::OpenGame(sFolder.string(), &error));
    CHECK(Game_Start());
}

static void CloseGame() {
    Game_Stop();
    Copy::CloseGame();
}

static bool IsPlaying() {
    return D_005E7E30[0].handle != 0;
}

// The picture that the last frame drew, or -1 if the movie had no new one.
static int DrawnPicture() {
    const MoviePicture* picture = static_cast<const MoviePicture*>(D_005E7E30[0].work);
    return picture != nullptr && picture->address != 0 ? picture->number : -1;
}

// Runs a frame, and adds what it sounds like to the samples.
static void RunFrame(std::vector<short>* samples = nullptr) {
    static int count;
    CHECK(Ps2Host::UpdateWindow());
    Game_RunFrame();
    for (int block = count * 25 / 4; block < (count + 1) * 25 / 4; block++) {
        short mixed[Ps2Host::kSoundBlockLength * 2] = {};
        Ps2Host::MixSound(mixed);
        if (samples) {
            samples->insert(samples->end(), std::begin(mixed), std::end(mixed));
        }
    }
    count++;
}

static bool IsSilent(const std::vector<short>& samples) {
    return std::all_of(samples.begin(), samples.end(), [](short sample) { return sample == 0; });
}

// How many pieces the heaps are in, which a movie leaves as it was.
static std::array<int, 3> CountPieces() {
    std::array<int, 3> pieces = {};
    const cHeap* const heaps[] = {D_003C3CF0, &D_00754210, &D_00754220};
    for (size_t i = 0; i < 3; i++) {
        for (const cHeapBlk* block = heaps[i]->head; block != nullptr; block = block->next) {
            pieces[i]++;
        }
    }
    return pieces;
}

// Runs the game until it plays a movie. Returns what the heaps were like just before that.
static std::array<int, 3> RunUntilMovie() {
    std::array<int, 3> pieces = {};
    for (int i = 0; i < 60 && !IsPlaying(); i++) {
        pieces = CountPieces();
        RunFrame();
    }
    CHECK(IsPlaying());
    return pieces;
}

static void RunUntilPicture(int number) {
    for (int i = 0; i < 100 && DrawnPicture() != number; i++) {
        RunFrame();
    }
    CHECK(DrawnPicture() == number);
}

static void RunFrames(int count) {
    for (int i = 0; i < count; i++) {
        RunFrame();
    }
}

// Whether the task that runs the title screen and the rest of the game was started.
static bool HasTitle() {
    return static_cast<const cTaskWork*>(D_00752C00.works)->running != 0;
}

// Whether the game goes on after a movie, with nothing left of it.
static bool GoesOn() {
    RunFrames(5);
    return HasTitle() && !IsPlaying() && !(D_007474A0.flags5E0 & kLocked) && !(D_007474A0.flags5E4 & MOVIE_SYS_PLAYING);
}

// What the player makes of a block's colour.
static uint32_t PixelOf(int number, int column, int row) {
    const std::array<int, 3> colour = MovieColour(number, column, row);
    const std::vector<unsigned char> brightness(256, static_cast<unsigned char>(colour[0])),
        blue(64, static_cast<unsigned char>(colour[1])), red(64, static_cast<unsigned char>(colour[2]));
    unsigned int pixels[256];
    Ps2Host::ConvertMpegBlock({16, 16, brightness.data(), blue.data(), red.data(), 1, 1}, 0, 0, pixels);
    return pixels[0] & 0xFFFFFF;
}

// Whether the picture fills the screen, and is smoothed.
static bool IsDrawn(int number, int width) {
    const Ps2Host::Buffer drawn = {0x70 * 32, D_003C1180 / 64, Ps2Host::kColour32};
    const auto at = [&](int x, int y) { return ReadPixel(drawn, x, y) & 0xFFFFFF; };
    // The first and the last pixel on the screen that show nothing but this block. Smoothing mixes in what is half a
    // pixel of the movie to either side.
    const auto ends = [](int block, int movieSize, int screenSize) {
        const double scale = static_cast<double>(movieSize) / screenSize;
        const double last = std::ceil((block * kBlock + kBlock - 0.5) / scale) - 1;
        return std::array<int, 2>{static_cast<int>(std::ceil((block * kBlock + 0.5) / scale)), static_cast<int>(last)};
    };
    for (int row = 0; row < kHeight / kBlock; row++) {
        for (int column = 0; column < width / kBlock; column++) {
            for (const int x : ends(column, width, D_003C1180)) {
                for (const int y : ends(row, kHeight, D_003C118C)) {
                    if (at(x, y) != PixelOf(number, column, row)) {
                        return false;
                    }
                }
            }
        }
    }
    // Halfway between two blocks is halfway between their colours.
    const int column = width / kBlock / 8;
    for (int shift = 0; shift < 24; shift += 8) {
        const int left = PixelOf(number, column - 1, 0) >> shift & 0xFF,
                  right = PixelOf(number, column, 0) >> shift & 0xFF;
        const int y = ends(0, kHeight, D_003C118C)[1];
        if (std::abs(static_cast<int>(at(D_003C1180 / 8, y) >> shift & 0xFF) - (left + right) / 2) > 1) {
            return false;
        }
    }
    // There's nothing to the left of the first pixel or above it.
    return at(0, 0) == PixelOf(number, 0, 0);
}

// How loud the game plays its first movie: the loudest, or less with surround sound.
static double Gain(bool isSurround) {
    return std::pow(10, VolumeTable()[isSurround ? 0x50 : 0x7F] / 200.0);
}

// Whether these samples are the movie's sound after some silence.
static bool HasSound(const std::vector<short>& samples, double gain) {
    size_t start = 0;
    while (start < samples.size() && samples[start] == 0) {
        start++;
    }
    size_t first = 0;
    while (std::abs(sSound[first] * gain) < 1) {
        first++;
    }
    int wrong = 0;
    for (size_t i = first; i < sSound.size() && start + i - first < samples.size(); i++) {
        wrong += std::abs(samples[start + i - first] - sSound[i] * gain) > 1;
    }
    return wrong == 0 && samples.size() - start + first >= sSound.size() - 8;
}

// The movie comes before everything else that there is to see.
static void TestWhole() {
    OpenGame();
    const std::array<int, 3> pieces = RunUntilMovie();
    CHECK((D_007474A0.flags5E0 & kLocked) == kLocked && (D_007474A0.flags5E4 & MOVIE_SYS_PLAYING));
    std::vector<int> numbers, expected;
    std::vector<short> samples;
    int wrong = 0;
    for (int i = 0; i < 100 && IsPlaying(); i++) {
        RunFrame(&samples);
        if (DrawnPicture() >= 0) {
            numbers.push_back(DrawnPicture());
            wrong += !IsDrawn(DrawnPicture(), kFirstWidth) || HasTitle();
        }
    }
    for (int i = 0; i < kPictures; i++) {
        expected.push_back(i);
    }
    CHECK(numbers == expected);
    CHECK(wrong == 0);
    CHECK(HasSound(samples, Gain(false)));
    CHECK(!IsPlaying() && CountPieces() == pieces);
    CHECK(GoesOn());
    CloseGame();
}

// Start does nothing in the first second or so.
static void TestSkip() {
    const auto press = [](int number) {
        RunUntilPicture(number - 1);
        SDL_SetJoystickVirtualButton(sGamepad, SDL_GAMEPAD_BUTTON_START, true);
        RunFrame();
        CHECK(DrawnPicture() == number && (D_007474A0.trg & (1ll << kStartBit)));
        SDL_SetJoystickVirtualButton(sGamepad, SDL_GAMEPAD_BUTTON_START, false);
        RunFrame();
    };
    OpenGame();
    RunUntilMovie();
    press(kFirstToSkip - 1);
    CHECK(DrawnPicture() == kFirstToSkip);
    CloseGame();

    OpenGame();
    const std::array<int, 3> pieces = RunUntilMovie();
    press(kFirstToSkip);
    CHECK(!IsPlaying() && CountPieces() == pieces);
    std::vector<short> samples;
    RunFrame(&samples);
    CHECK(IsSilent(samples));
    CHECK(GoesOn());
    CloseGame();
}

// The game goes on without a movie that isn't there or can't be played.
static void TestMissing() {
    for (const First first : {kNone, kBroken}) {
        OpenGame(first);
        RunFrames(20);
        CHECK(GoesOn());
        CloseGame();
    }
}

static void TestChoice() {
    const int files[] = {0, 5, 2, 3, 4, 1};
    for (int number = GAME_MOVIE_COUNT; number > 0; number--) {
        const int file = files[number - 1];
        Game_ChooseMovie(number);
        OpenGame();
        RunUntilMovie();
        CHECK(D_005E7E30[0].unk64 == MovieFile(file));
        RunUntilPicture(1);
        CHECK(IsDrawn(1, file == 0 ? kFirstWidth : kOtherWidth));
        if (file > 0) {
            RunUntilPicture(CountPictures(file) - 1);
            CHECK(GoesOn());
        }
        CloseGame();
        CHECK(!IsPlaying());
    }
}

// A menu starts a movie paused, and lets it go once its first picture is there.
static void TestPause() {
    OpenGame(kNone);
    RunFrames(20);
    CHECK(HasTitle());
    const std::array<int, 3> pieces = CountPieces();
    const unsigned int movie = static_cast<unsigned int>(cMovie_Start(&D_005E79D0, 3, 0));
    CHECK(movie != 0 && cMovie_GetStatus(&D_005E79D0, movie) == 1);
    RunUntilPicture(0);
    RunFrames(4);
    CHECK(cMovie_GetStatus(&D_005E79D0, movie) == 2 && DrawnPicture() == -1 && IsDrawn(0, kOtherWidth));
    cMovie_haltActive(&D_005E79D0, movie);
    RunUntilPicture(1);
    CHECK(IsDrawn(1, kOtherWidth));

    // A restart ends it.
    D_007474A0.flags |= kRestartFlag;
    RunFrame();
    CHECK(!IsPlaying() && CountPieces() == pieces && cMovie_GetStatus(&D_005E79D0, movie) == 0);
    RunFrames(20);
    CHECK(GoesOn());
    CloseGame();
}

static void TestVolume() {
    OpenGame();
    SdeSystemOutModeSet(2);
    RunUntilMovie();
    std::vector<short> samples;
    while (IsPlaying()) {
        RunFrame(&samples);
    }
    CHECK(HasSound(samples, Gain(true)));
    SdeSystemOutModeSet(1);
    CloseGame();

    // To half of the volume in 4 frames, by the same amount in each
    OpenGame();
    RunUntilMovie();
    MovieVolume* volume = reinterpret_cast<MovieVolume*>(D_005E7E30[0].unk44);
    CHECK(volume->now == 127 && volume->full == 127);
    volume->part = 0.5f;
    volume->frames = 4;
    for (const float expected : {111.125f, 95.25f, 79.375f, 63.5f, 63.5f}) {
        RunFrame();
        CHECK(std::abs(volume->now - expected) < 0.001f);
    }
    CloseGame();
}

// The contents of video memory after each frame of a movie.
static std::vector<std::vector<uint8_t>> RecordFrames() {
    OpenGame();
    RunUntilMovie();
    std::vector<std::vector<uint8_t>> frames;
    for (int i = 0; i < 6; i++) {
        RunFrame();
        Ps2Host::FinishDrawing();
        CHECK(DrawnPicture() < 0 || IsDrawn(DrawnPicture(), kFirstWidth));
        frames.emplace_back(Ps2Host::videoMemory, Ps2Host::videoMemory + Ps2Host::kMemorySize);
    }
    CloseGame();
    return frames;
}

static void TestSame() {
    SDL_GPUDevice* device = OpenTestDevice(Ps2Host::kShaderFormat);
    const auto expected = RecordFrames();
    CHECK(expected.front() != expected.back());
    Ps2Host::SetRenderer(Ps2Host::MakeGraphicsCardRenderer(device, {SCALE_ONE, SCALE_ONE}));
    const auto drawn = RecordFrames();
    CHECK(drawn == expected);
    Ps2Host::SetRenderer(nullptr);
    SDL_DestroyGPUDevice(device);
}

int main(int argc, char** argv) {
    if (!StartPs2()) {
        return 1;
    }
    Ps2Host::SkipWaits(true);
    MakeFolder();
    if (argc == 2 && std::string(argv[1]) == "same") {
        TestSame();
        return Finish();
    }
    IgnoreRealGamepads();
    Ps2Host::RunHeadless();
    CHECK(Ps2Host::OpenWindow("Test") && Ps2Host::OpenInput());
    sGamepad = AttachGamepad();
    ReleaseTriggers(sGamepad);
    // A smaller screen is quicker to draw.
    sScreen[0] = 128;
    sScreen[1] = 64;
    TestWhole();
    TestSkip();
    TestMissing();
    TestPause();
    TestVolume();
    TestChoice();
    Detach(sGamepad);
    Ps2Host::CloseInput();
    Ps2Host::CloseWindow();
    return Finish();
}
