// Checks the player for movies on made-up ones. It takes the sound from the library's mixer, so that every sample can
// be checked and nothing has to wait.
#include <cmath>
#include <map>
#include <string>
#include <vector>

#include <SDL3/SDL_main.h>

#include "audio/mixer.h"
#include "bindings/cri.h"
#include "bindings/graphics.h"
#include "bindings/movies.h"
#include "bindings/sofdec.h"
#include "bindings/system.h"
#include "copy/copy.h"
#include "made_up_movie.h"
#include "ps2host/audio.h"
#include "ps2host/memory.h"
#include "ps2host/mpeg.h"
#include "ps2host/time.h"

constexpr int kPartition = 0x80;
constexpr int kStopped = 0, kStarting = 1, kPlaying = 2, kFinished = 3, kFailed = 4;
constexpr int kWidth = 64, kHeight = 48;
constexpr double kSamplesPerPicture = kSoundRate * 1001 / 30000.0;

enum File { kLong, kSilent, kShortSound, kOtherRate, kScrambled, kCut, kDamaged, kNoMovie, kNoPictures, kLarge };
constexpr int kLongPictures = 200, kShortPictures = 20;
static std::vector<short> sSound; // of the long one

static void MakeGame() {
    const Bytes video = MakeMovieVideo(kWidth, kHeight, kLongPictures);
    AdxOptions options;
    options.channels = 2;
    const Bytes sound = MakeAdx(MakeTones({440, 660}, static_cast<int>(kLongPictures * kSamplesPerPicture)), options);
    sSound = DecodeAdx(sound, AdxKey());

    const Bytes shortVideo = MakeMovieVideo(kWidth, kHeight, kShortPictures);
    const Bytes shortSound = MakeAdx(MakeTones({523}, 9000));
    Bytes otherRate = shortSound, scrambled = shortSound;
    PutBig(&otherRate, 8, 22050, 4);
    scrambled[19] = 8;
    const Bytes whole = MakeMovie(shortVideo, shortSound);
    const Bytes cut(whole.begin(), whole.end() - 2048 * 2);
    Bytes damaged = whole;
    damaged[2048 * 3] = 1; // the start of a packet
    Save("movies.afs",
         MakeAfs({MakeMovie(video, sound, true), MakeMovie(shortVideo, {}), whole, MakeMovie(shortVideo, otherRate),
                  MakeMovie(shortVideo, scrambled), cut, damaged, Pattern(5000, 3), MakeMovie({}, shortSound),
                  MakeMovie(MakeMovieVideo(kWidth + 16, kHeight, 3), {})}));
}

// The game's memory: where it is, and which parts of it are in use. The player calls these two by their addresses.
constexpr unsigned int kMemory = 0x01000000, kPartSize = 0x40000, kAllocate = 0x00100000, kFree = 0x00100004;
static bool sIsUsed[64];

static unsigned int Allocate(unsigned int object, unsigned int size) {
    CHECK(object == kMemory && size <= kPartSize);
    unsigned int i = 0;
    while (sIsUsed[i]) {
        i++;
    }
    sIsUsed[i] = true;
    return kMemory + i * kPartSize;
}

static void Free(unsigned int object, unsigned int memory) {
    const unsigned int i = (memory - kMemory) / kPartSize;
    CHECK(object == kMemory && sIsUsed[i]);
    sIsUsed[i] = false;
}

static int CountUsed() {
    return static_cast<int>(std::count(std::begin(sIsUsed), std::end(sIsUsed), true));
}

static void* Create() {
    MovieLimits limits = {};
    limits.width = kWidth;
    limits.height = kHeight;
    limits.pictures = 3;
    limits.layout = MOVIE_LAYOUT_COLUMNS;
    return func_00343E28(&limits);
}

static bool HasColours(const MoviePicture& picture) {
    const unsigned int* pixels = static_cast<const unsigned int*>(Ps2Host::PointerTo(picture.address));
    for (int column = 0; column < kWidth / 16; column++) {
        for (int row = 0; row < kHeight / 16; row++) {
            const std::array<int, 3> colour = MovieColour(picture.number, column, row);
            const std::vector<unsigned char> brightness(256, static_cast<unsigned char>(colour[0])),
                blue(64, static_cast<unsigned char>(colour[1])), red(64, static_cast<unsigned char>(colour[2]));
            unsigned int expected[256];
            Ps2Host::ConvertMpegBlock({16, 16, brightness.data(), blue.data(), red.data(), 1, 1}, 0, 0, expected);
            if (!std::equal(expected, expected + 256, pixels)) {
                return false;
            }
            pixels += 256;
        }
    }
    return true;
}

// Plays a movie as the game does, a frame at a time.
class Viewer {
  public:
    void* const movie = Create();
    std::vector<int> numbers; // for each frame the picture's, or -1 if there was no new one
    std::vector<short> sound;
    double speed = 1;                      // of the device
    int size = Ps2Host::kSoundBlockLength; // how many samples it takes at a time
    bool isWrong = false;

    explicit Viewer(int file) {
        mwPlyStartAfs(movie, kPartition, file);
    }

    ~Viewer() {
        Forward3443E0_3443C8(movie, 0, 0, 0);
    }

    int Status() const {
        return mwPlyGetStat(static_cast<MwsfHn*>(movie));
    }

    // Returns the number of the frame's new picture, or -1.
    int Run(int vblanks = 2) {
        for (int i = 0; i < vblanks; i++) {
            sceGsSyncV(0);
        }
        // The device plays what was there before this frame.
        for (owed += speed * vblanks / 2 * kSamplesPerPicture; owed >= size; owed -= size) {
            for (int i = 0; i < size; i += Ps2Host::kSoundBlockLength) {
                short block[Ps2Host::kSoundBlockLength * 2] = {};
                Ps2Host::MixSound(block);
                sound.insert(sound.end(), std::begin(block), std::end(block));
            }
        }
        int id;
        MoviePicture picture;
        std::memset(&picture, 0xEE, sizeof(picture));
        const int result = func_003447A8(movie, &id, &picture);
        CHECK(id == picture.id && (result == 1) == (id >= 0) && (result == 1) == (picture.address != 0));
        if (result == 1) {
            isWrong = isWrong || picture.width != kWidth || picture.height != kHeight || !HasColours(picture);
            if (last >= 0) {
                mwPlyRelFrm(movie, last);
            }
            last = id;
        }
        numbers.push_back(result == 1 ? picture.number : -1);
        Forward325F20_3466A8(nullptr, 0, 0, 0);
        return numbers.back();
    }

  private:
    int last = -1;
    double owed = 0;
};

static bool IsSilent(const std::vector<short>& samples) {
    return std::all_of(samples.begin(), samples.end(), [](short sample) { return sample == 0; });
}

// Each picture has its own frame, and every sample is there.
static void TestWhole() {
    Viewer viewer(kLong);
    CHECK(viewer.Status() == kStarting);
    CHECK(viewer.Run() == -1 && viewer.Status() == kPlaying);
    CHECK(viewer.Run() == 0 && IsSilent(viewer.sound));
    const size_t start = viewer.sound.size();
    for (int i = 1; i < kLongPictures; i++) {
        CHECK(viewer.Run() == i);
        CHECK(viewer.Status() == kPlaying);
    }
    CHECK(viewer.Run() == -1);
    for (int i = 0; i < 2 && viewer.Status() == kPlaying; i++) {
        CHECK(viewer.Run() == -1);
    }
    CHECK(viewer.Status() == kFinished && !viewer.isWrong);
    CHECK(viewer.sound.size() >= start + sSound.size());
    CHECK(std::equal(sSound.begin(), sSound.end(), viewer.sound.begin() + static_cast<ptrdiff_t>(start)));
    CHECK(viewer.Run() == -1 && viewer.Status() == kFinished);
}

// Checks that pictures come in order, and how far the last one is from the sound, in pictures.
static double GetDistance(const Viewer& viewer) {
    int last = -1;
    for (const int number : viewer.numbers) {
        CHECK(number == -1 || number > last);
        last = std::max(last, number);
    }
    int played = 0; // the first samples are silent
    for (size_t i = 0; i < viewer.sound.size(); i += 2) {
        played += viewer.sound[i] != 0 || played > 0;
    }
    return last - played / kSamplesPerPicture;
}

static void TestTogether() {
    // A device that's a little too fast or too slow
    for (const double speed : {1.02, 0.98}) {
        Viewer viewer(kLong);
        viewer.speed = speed;
        for (int i = 0; i < kLongPictures * 9 / 10; i++) {
            viewer.Run();
            CHECK(std::abs(GetDistance(viewer)) < 2.5);
        }
        const auto changes = std::count(viewer.numbers.begin(), viewer.numbers.end(), -1);
        CHECK(speed > 1 ? changes == 1 : changes >= 3 && changes <= 5);
        CHECK(!viewer.isWrong);
    }

    // A device that takes a lot at a time doesn't make the pictures uneven. If it's far ahead, they're put right once.
    for (const int size : {1024, 1536, 3328, 3584, 4864, 8192}) {
        Viewer viewer(kLong);
        viewer.size = size;
        for (int i = 0; i < kLongPictures * 9 / 10; i++) {
            viewer.Run();
        }
        int changes = 0;
        for (size_t i = 1; i < viewer.numbers.size(); i++) {
            changes += viewer.numbers[i] != viewer.numbers[i - 1] + 1;
        }
        CHECK(changes == (size > 3000));
        CHECK(std::abs(GetDistance(viewer)) < 2 + size / kSamplesPerPicture);
    }

    // Frames that take too long
    Viewer viewer(kLong);
    for (int i = 0; i < 20; i++) {
        viewer.Run();
    }
    CHECK(viewer.numbers.back() == 18);
    CHECK(viewer.Run(7) == 21 || viewer.numbers.back() == 22);
    CHECK(viewer.Run(40) >= 40);
    CHECK(std::abs(GetDistance(viewer)) < 2);

    // The sound stands still for a while, and the pictures wait for it afterwards.
    viewer.speed = 0;
    const int before = viewer.numbers.back();
    for (int i = 0; i < 15; i++) {
        viewer.Run();
    }
    CHECK(viewer.numbers.back() == before + 15);
    viewer.speed = 1;
    for (int i = 0; i < 10; i++) {
        CHECK(viewer.Run() == -1);
    }
    for (int i = 0; i < 10; i++) {
        viewer.Run();
    }
    CHECK(viewer.numbers.back() > before + 15 && std::abs(GetDistance(viewer)) < 2);
    CHECK(!viewer.isWrong);
}

// Without a device, the pictures go on alone.
static void TestNoDevice() {
    Viewer viewer(kLong);
    viewer.speed = 0;
    viewer.Run();
    for (int i = 0; i < kLongPictures; i++) {
        CHECK(viewer.Run() == i);
    }
    CHECK(viewer.Run() == -1 && viewer.Status() == kFinished);
    CHECK(!viewer.isWrong);
}

// The sound waits for the first picture, whatever the game does before that.
static void TestStart() {
    Viewer viewer(kLong);
    func_00345F48(viewer.movie, 1);
    Forward325F20_3466A8(nullptr, 0, 0, 0);
    func_00345F48(viewer.movie, 0);
    CHECK(viewer.Run() == 0 && IsSilent(viewer.sound));
    CHECK(viewer.Run() == 1 && !IsSilent(viewer.sound));
}

static void TestPause() {
    Viewer viewer(kLong);
    func_00345F48(viewer.movie, 1);
    CHECK(func_00345B88(viewer.movie) == 1);
    viewer.Run();
    CHECK(viewer.Run() == 0); // the first picture is there at once
    for (int i = 0; i < 10; i++) {
        CHECK(viewer.Run() == -1 && viewer.Status() == kPlaying);
    }
    CHECK(IsSilent(viewer.sound));
    func_00345F48(viewer.movie, 0);
    CHECK(func_00345B88(viewer.movie) == 0);
    for (int i = 1; i < 10; i++) {
        CHECK(viewer.Run() == i);
    }
    func_00345F48(viewer.movie, 1);
    const size_t size = viewer.sound.size();
    for (int i = 0; i < 100; i++) {
        CHECK(viewer.Run() == -1);
    }
    CHECK(IsSilent({viewer.sound.begin() + static_cast<ptrdiff_t>(size), viewer.sound.end()}));
    func_00345F48(viewer.movie, 0);
    for (int i = 10; i < 20; i++) {
        CHECK(viewer.Run() == i);
    }

    // 6.02 dB less is half as loud.
    mwPlySetOutVol(viewer.movie, -60);
    const size_t loud = viewer.sound.size();
    viewer.Run();
    viewer.Run();
    const auto loudest = [&](size_t start, size_t end) {
        return *std::max_element(viewer.sound.begin() + static_cast<ptrdiff_t>(start),
                                 viewer.sound.begin() + static_cast<ptrdiff_t>(end));
    };
    CHECK(std::abs(loudest(loud, viewer.sound.size()) - loudest(size - 3000, size) * 0.501187) < 10);
    CHECK(!viewer.isWrong);

    // It can be stopped, and another one started.
    Forward345EE0_345EC8(viewer.movie, 0, 0, 0);
    CHECK(viewer.Status() == kStopped && viewer.Run() == -1);
    mwPlyStartAfs(viewer.movie, kPartition, kShortSound);
    viewer.Run();
    for (int i = 0; i < kShortPictures; i++) {
        CHECK(viewer.Run() == i);
    }
    CHECK(viewer.Run() == -1 && viewer.Status() == kFinished);
}

// How many pictures a movie shows before it ends with this status. The last one of a damaged movie can be anything.
static int CountPictures(int file, int status, bool isDamaged = false) {
    Viewer viewer(file);
    int count = 0;
    for (int i = 0; i < 100 && (viewer.Status() == kStarting || viewer.Status() == kPlaying); i++) {
        const int number = viewer.Run();
        CHECK(number == -1 || number == count);
        count += number >= 0;
    }
    CHECK(viewer.Status() == status && (isDamaged || !viewer.isWrong));
    return count;
}

static void TestErrors() {
    CHECK(CountPictures(kSilent, kFinished) == kShortPictures);
    CHECK(CountPictures(kShortSound, kFinished) == kShortPictures);
    CHECK(CountPictures(kOtherRate, kFinished) == kShortPictures);
    CHECK(CountPictures(kScrambled, kFinished) == kShortPictures);
    const int cut = CountPictures(kCut, kFinished, true);
    CHECK(cut > 0 && cut <= kShortPictures);
    CountPictures(kDamaged, kFailed);
    CountPictures(kNoMovie, kFailed);
    CountPictures(kNoPictures, kFailed);
    CHECK(CountPictures(kLarge, kFailed) == 0);
    CHECK(CountPictures(99, kFailed) == 0);

    MovieLimits limits = {};
    limits.width = kWidth;
    limits.height = kHeight;
    limits.pictures = 3;
    CHECK(func_00343E28(&limits) == nullptr); // another layout
    limits.layout = MOVIE_LAYOUT_COLUMNS;
    limits.pictures = 100;
    CHECK(func_00343E28(&limits) == nullptr);

    CHECK(CountUsed() == 0);
    std::vector<void*> all;
    for (int i = 0; i < 8; i++) {
        all.push_back(Create());
        CHECK(all.back() != nullptr);
    }
    CHECK(Create() == nullptr && CountUsed() == 8);
    Forward3443E0_3443C8(all[3], 0, 0, 0);
    CHECK(CountUsed() == 7);
    CHECK(mwPlyGetStat(static_cast<MwsfHn*>(all[3])) == kStopped);
    mwPlyStartAfs(all[3], kPartition, kLong);
    mwPlySetOutVol(all[3], 0);
    mwPlyRelFrm(all[3], 0);
    mwPlyRelFrm(all[2], 77);
    mwPlyFinishSfdFx();
    CHECK(CountUsed() == 0);
}

// A packet is only read once all of it is there.
static void TestPackets() {
    const auto read = [](const Bytes& data) {
        SofdecPacket packet;
        for (size_t size = 0; size < data.size(); size++) {
            const Bytes part(data.begin(), data.begin() + static_cast<ptrdiff_t>(size));
            CHECK(Sofdec_ReadPacket(part.data(), part.size(), &packet) == 0);
        }
        const int size = Sofdec_ReadPacket(data.data(), data.size(), &packet);
        CHECK(size == static_cast<int>(data.size()));
        const bool isStream = packet.stream == SOFDEC_VIDEO || packet.stream == SOFDEC_SOUND;
        return std::pair(packet.stream, isStream ? Bytes(packet.data, packet.data + packet.size) : Bytes());
    };
    using Result = std::pair<SofdecKind, Bytes>;
    CHECK(read({0, 0, 1, 0xB9}) == Result(SOFDEC_END, {}));
    CHECK(read({0, 0, 1, 0xBA, 0x21, 0, 1, 0, 1, 0x80, 0, 1}) == Result(SOFDEC_OTHER, {}));
    CHECK(read({0, 0, 1, 0xBE, 0, 3, 0x0F, 0xFF, 0xFF}) == Result(SOFDEC_OTHER, {}));
    CHECK(read({0, 0, 1, 0xC1, 0, 2, 0x0F, 7}) == Result(SOFDEC_OTHER, {})); // a second sound
    CHECK(read({0, 0, 1, 0xE0, 0, 3, 0x0F, 7, 8}) == Result(SOFDEC_VIDEO, {7, 8}));
    CHECK(read({0, 0, 1, 0xC0, 0, 9, 0xFF, 0x40, 4, 0x21, 0, 1, 0, 1, 9}) == Result(SOFDEC_SOUND, {9}));
    CHECK(read({0, 0, 1, 0xE0, 0, 11, 0x31, 0, 1, 0, 1, 0x11, 0, 1, 0, 1, 9}) == Result(SOFDEC_VIDEO, {9}));
    const Bytes wrong[] = {{1, 0, 1, 0xE0, 0, 2, 0x0F, 7},
                           {0, 0, 1, 0xB3, 0, 2, 0x0F, 7},
                           {0, 0, 1, 0xBA, 0x44, 0, 4, 0, 4, 1, 0, 0, 3, 0xF8}, // MPEG-2's
                           {0, 0, 1, 0xE0, 0, 2, 0x80, 7},
                           {0, 0, 1, 0xE0, 0, 3, 0x21, 0, 1},
                           {0, 0, 1, 0xE0, 0, 2, 0xFF, 0xFF},
                           {0, 0, 1, 0xE0, 0, 0}};
    for (const Bytes& data : wrong) {
        SofdecPacket packet;
        CHECK(Sofdec_ReadPacket(data.data(), data.size(), &packet) == -1);
    }
}

int main(int, char**) {
    CHECK(Ps2_Start());
    MakeFolder();
    MakeGame();
    Save("_DATA.AFS", MakeAfs({}));
    Save("GODHAND.FST", MakeListOf({}));
    Save("SLUS_215.03", MakeProgram({}));
    std::string error;
    CHECK(Copy::OpenGame(sFolder.string(), &error));
    CHECK(func_00322AF8(kPartition, "movies.afs", nullptr, nullptr) == 0);
    Ps2Host::SkipWaits(true);
    Ps2Host::AddFunction(kAllocate, reinterpret_cast<Ps2HostFunction>(Allocate));
    Ps2Host::AddFunction(kFree, reinterpret_cast<Ps2HostFunction>(Free));
    const float setup[8] = {59.94f};
    func_003452D8(const_cast<float*>(setup));
    mwPlySetMallocFn(Ps2Host::PointerTo(kAllocate), Ps2Host::PointerTo(kFree), Ps2Host::PointerTo(kMemory));
    TestPackets();
    TestWhole();
    TestTogether();
    TestNoDevice();
    TestStart();
    TestPause();
    TestErrors();
    Copy::CloseGame();
    return Finish();
}
