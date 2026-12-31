// Plays a made-up movie with the game's function for one frame of a movie: the pictures that it finds, how the volume
// moves, and what ends the movie. Nothing is drawn.
#include <cstring>
#include <string>

#include <SDL3/SDL_main.h>

#include "copy/copy.h"
#include "game_memory.h"
#include "made_up_movie.h"
#include "ps2host/time.h"

extern "C" {
#include "bindings/cri.h"
#include "bindings/movies.h"
#include "game/data.h"
#include "game/game.h"
#include "godhand/cMovie.h"
#include "godhand/gameWork.h"
#include "godhand/mwsfPlay.h"

void func_0030ECF8(int keep);
int sceGsSyncV(int mode);
}

constexpr int kPartition = 0x80, kWidth = 64, kHeight = 48, kPictures = 40;
constexpr int kFirstToSkip = 31; // counted from 0

static cMovieTrack& sTrack = D_005E7E30[0];

static unsigned int Allocate(unsigned int, unsigned int size) {
    return AddressOf(Make<char>(size));
}

static void Free(unsigned int, unsigned int) {
}

static void Start(int flags) {
    MovieLimits limits = {};
    limits.width = kWidth;
    limits.height = kHeight;
    limits.pictures = 3;
    limits.layout = MOVIE_LAYOUT;
    MwsfdHn* const player = static_cast<MwsfdHn*>(func_00343E28(&limits));
    CHECK(player != nullptr);
    mwPlyStartAfs(player, kPartition, 0);
    sTrack = {};
    sTrack.handle = player;
    sTrack.work = static_cast<MwsfPlayRec*>(_MemoryAlloc(sizeof(MwsfPlayRec), 0x40, &D_00754200));
    sTrack.id58 = sTrack.id5C = -1;
    sTrack.w = kWidth;
    sTrack.h = kHeight;
    sTrack.flags = flags;
    sTrack.vol = sTrack.volBase = 100;
    sTrack.volScale = 1;
}

// Returns the number of the picture that the frame found, or -1.
static int RunFrame() {
    sceGsSyncV(0);
    sceGsSyncV(0);
    func_002D3750(&sTrack);
    Forward325F20_3466A8(nullptr, 0, 0, 0);
    if (sTrack.handle == nullptr || sTrack.work->w00 == 0) {
        return -1;
    }
    CHECK(AddressOf(sTrack.cell18) == static_cast<unsigned int>(sTrack.work->w00));
    const int number = sTrack.work->scaledB;
    const unsigned int first = *reinterpret_cast<const unsigned int*>(&*sTrack.cell18);
    CHECK(first == MoviePixel(number, 0, 0));
    return number;
}

static void TestWhole() {
    Start(0);
    int last = -1;
    for (int i = 0; i < kPictures * 2 && sTrack.handle != nullptr; i++) {
        const int number = RunFrame();
        CHECK(number == -1 || number == last + 1);
        last = number == -1 ? last : number;
    }
    CHECK(last == kPictures - 1);
    CHECK(sTrack.handle == nullptr && sTrack.work == nullptr); // it ended on its own
    func_002D3750(&sTrack);                                    // nothing plays
    CHECK(sTrack.handle == nullptr);
}

// The volume goes to its new level in a number of frames.
static void TestVolume() {
    Start(0);
    sTrack.volScale = 0.5f;
    sTrack.volFrames = 4;
    for (const float volume : {87.5f, 75.0f, 62.5f, 50.0f, 50.0f}) {
        RunFrame();
        CHECK(sTrack.vol == volume);
    }
    func_002D42E0(&sTrack);
    RunFrame();
    CHECK(sTrack.handle == nullptr);
}

// A button ends a movie that allows it, once it has shown 31 pictures.
static void TestSkip() {
    for (const int flags : {0, MOVIE_TRACK_SKIP}) {
        Start(flags);
        D_00747640 = MOVIE_SKIP_PAD;
        int last = -1;
        while (sTrack.handle != nullptr) {
            const int number = RunFrame();
            last = number == -1 ? last : number;
        }
        CHECK(last == (flags == 0 ? kPictures - 1 : kFirstToSkip));
        D_00747640 = 0;
    }
}

int main(int, char**) {
    if (!StartPs2()) {
        return 1;
    }
    MakeFolder();
    Save("movies.afs", MakeAfs({MakeMovie(MakeMovieVideo(kWidth, kHeight, kPictures), {})}));
    Save("_DATA.AFS", MakeAfs({}));
    Save("GODHAND.FST", MakeListOf({}));
    Save("SLUS_215.03", MakeGameProgram());
    std::string error;
    CHECK(Copy::OpenGame(sFolder.string(), &error) && Game_LoadData());
    func_0030ECF8(0);
    CHECK(func_00322AF8(kPartition, "movies.afs", nullptr, nullptr) == 0);
    Ps2Host::SkipWaits(true);
    const float setup[8] = {59.94f};
    mwPlyInitSfdFx(const_cast<float*>(setup));
    mwPlySetMallocFn(PointerTo(Share(Allocate).address), PointerTo(Share(Free).address), nullptr);
    TestWhole();
    TestVolume();
    TestSkip();
    Copy::CloseGame();
    return Finish();
}
