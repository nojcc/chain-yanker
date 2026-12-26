// CRI's player for Sofdec movies (mwPly), as far as the game uses it: MPEG-2 video, which libps2host
// decodes, with ADX sound. docs/movies.md describes the files and how picture and sound stay together.
//
// The PS2 reads and decodes in the background. Here Forward325F20_3466A8 reads ahead and decodes the
// sound, which the game calls each frame, and func_003447A8 decodes a picture when it's due.
#include "bindings/movies.h"

#include <cmath>
#include <cstring>
#include <vector>

#include <SDL3/SDL_log.h>

#include "bindings/adx.h"
#include "bindings/cri.h"
#include "bindings/cri_internal.h"
#include "bindings/music.h"
#include "bindings/sofdec.h"
#include "bindings/system.h"
#include "ps2host/audio.h"
#include "ps2host/memory.h"
#include "ps2host/mpeg.h"

namespace {

constexpr int kMaxMovies = 8;
constexpr int kMaxPictures = 8;

constexpr size_t kReadSize = 0x10000;

// How far ahead to decode the sound, in samples: about 1.4 seconds. The game's frames can be late by that.
constexpr int kStreamLength = 65536;

// Blocks of each channel to decode at a time.
constexpr int kSoundBlocks = 64;

// In seconds. A larger difference between picture and sound is put right at once.
constexpr double kMaxDifference = 0.25;

// If none of the sound was played for this many seconds, there's no device to play it on.
constexpr double kMaxSilence = 1;

// A block of 16 by 16 pixels, 32 bits each.
constexpr int kBlockLength = 16, kBlockPixels = kBlockLength * kBlockLength;

enum Status { kStopped = 0, kStarting = 1, kPlaying = 2, kFinished = 3, kFailed = 4 };

struct Movie {
    bool isUsed;
    Status status;
    bool isPaused;
    int volume;

    // The file, and the part of it that was read but not taken apart yet
    int partition, index;
    GameFile file;
    uint64_t position;
    std::vector<unsigned char> data;
    size_t start;

    Ps2Host::MpegVideo* video;
    bool hasEnded; // it has all of the video's data
    bool isOver;   // there are no more pictures
    Ps2Host::MpegPicture picture;
    int number;   // the picture's, or -1 before the first one
    bool isTaken; // the game has it, or a later one

    bool hasSound;
    std::vector<unsigned char> sound; // what wasn't decoded yet
    AdxInfo info;
    AdxState state;
    int decoded; // samples
    Ps2Host::SoundStream* stream;

    // How long it has played, in seconds. It starts when the game takes the first picture, and goes by the vertical
    // blanks, so that pictures change as evenly as the game's frames.
    bool isStarted;
    unsigned int vblanks;
    double time;
    double soundTime;  // how much of the sound was played
    double difference; // how far the sound is ahead, on average, because a device takes many samples at a time
    double silence;    // how long the sound has stood still

    // Where the game gets its pictures
    unsigned int* memory;
    int pictureCount;
    int blocksPerPicture;
    bool isHeld[kMaxPictures];
};

Movie movies[kMaxMovies];

// Set by the game. The functions and the object are addresses.
double vblankRate = 60000.0 / 1001;
unsigned int allocateMemory, freeMemory, memoryObject;

} // namespace

// A handle is the movie's place, counted from 1, as an address. Nothing is there.
static Movie* Find(const void* handle) {
    const unsigned int place = Ps2Host::AddressOf(handle);
    return place >= 1 && place <= kMaxMovies && movies[place - 1].isUsed ? &movies[place - 1] : nullptr;
}

static int CountBlocks(int width, int height) {
    return (width + kBlockLength - 1) / kBlockLength * ((height + kBlockLength - 1) / kBlockLength);
}

static void CloseSound(Movie* movie) {
    if (movie->stream) {
        Ps2Host::CloseSoundStream(movie->stream);
        movie->stream = nullptr;
    }
    movie->hasSound = false;
    movie->sound.clear();
}

static void Stop(Movie* movie) {
    CloseSound(movie);
    if (movie->video) {
        Ps2Host::CloseMpegVideo(movie->video);
        movie->video = nullptr;
    }
    movie->data.clear();
    movie->status = kStopped;
}

static void Fail(Movie* movie, const char* reason) {
    SDL_LogError(SDL_LOG_CATEGORY_APPLICATION, "Can't play file %d of partition %d: %s", movie->index, movie->partition,
                 reason);
    Stop(movie);
    movie->status = kFailed;
}

// Takes the file's next packet. Returns false if there are no more.
static bool ReadPacket(Movie* movie) {
    std::vector<unsigned char>& data = movie->data;
    SofdecPacket packet;
    int size;
    while ((size = Sofdec_ReadPacket(data.data() + movie->start, data.size() - movie->start, &packet)) == 0) {
        data.erase(data.begin(), data.begin() + static_cast<std::ptrdiff_t>(movie->start));
        movie->start = 0;
        const size_t rest = data.size();
        const size_t count = static_cast<size_t>(std::min<uint64_t>(kReadSize, movie->file.size - movie->position));
        data.resize(rest + count);
        if (count == 0 || !Copy_ReadGameFile(&movie->file, movie->position, data.data() + rest, count)) {
            SDL_LogError(SDL_LOG_CATEGORY_APPLICATION, "A movie ends too early");
            data.clear();
            movie->position = movie->file.size;
            return false;
        }
        movie->position += count;
    }
    if (size < 0) {
        SDL_LogError(SDL_LOG_CATEGORY_APPLICATION, "A movie is damaged");
        data.clear();
        movie->start = 0;
        movie->position = movie->file.size;
        return false;
    }
    if (packet.stream == SOFDEC_END) {
        return false; // and it stays there
    }
    if (packet.stream == SOFDEC_VIDEO) {
        Ps2Host::AddMpegData(movie->video, packet.data, packet.size);
    } else if (packet.stream == SOFDEC_SOUND && movie->hasSound) {
        movie->sound.insert(movie->sound.end(), packet.data, packet.data + packet.size);
    }
    movie->start += static_cast<size_t>(size);
    return true;
}

// Decodes the next picture. Returns false if there are no more.
static bool DecodePicture(Movie* movie) {
    while (!Ps2Host::GetMpegPicture(movie->video, &movie->picture)) {
        if (movie->hasEnded) {
            movie->isOver = true;
            return false;
        }
        if (!ReadPacket(movie)) {
            Ps2Host::EndMpegVideo(movie->video);
            movie->hasEnded = true;
        }
    }
    movie->number++;
    movie->isTaken = false;
    return true;
}

static bool IsSoundOver(const Movie* movie) {
    return !movie->stream ||
           (movie->decoded >= movie->info.length && Ps2Host::GetSoundStreamLength(movie->stream) == 0);
}

// Decodes sound until enough is ready.
static void DecodeSound(Movie* movie) {
    AdxInfo& info = movie->info;
    std::vector<unsigned char>& sound = movie->sound;
    const AdxKey key = {};
    const size_t size = static_cast<size_t>(ADX_BLOCK_SIZE) * info.channels;
    while (movie->stream && movie->decoded < info.length &&
           kStreamLength - Ps2Host::GetSoundStreamLength(movie->stream) >= kSoundBlocks * ADX_BLOCK_LENGTH) {
        const int left = info.length - movie->decoded;
        const int blocks = std::min(kSoundBlocks, (left + ADX_BLOCK_LENGTH - 1) / ADX_BLOCK_LENGTH);
        while (sound.size() < blocks * size && ReadPacket(movie)) {
        }
        const int ready = std::min(blocks, static_cast<int>(sound.size() / size));
        short samples[kSoundBlocks * ADX_BLOCK_LENGTH * ADX_MAX_CHANNELS];
        const int decoded = Adx_Decode(&info, &key, &movie->state, sound.data(), ready, samples);
        sound.erase(sound.begin(), sound.begin() + static_cast<std::ptrdiff_t>(ready * size));
        const int count = std::min(decoded * ADX_BLOCK_LENGTH, left);
        Ps2Host::WriteSoundStream(movie->stream, samples, count);
        movie->decoded += count;
        if (decoded < blocks) {
            SDL_LogWarn(SDL_LOG_CATEGORY_APPLICATION, "A movie's sound ends too early");
            info.length = movie->decoded;
        }
    }
}

// Reads the header of the sound. A movie without any, or with sound that can't be played, plays anyway.
static void OpenSound(Movie* movie) {
    if (movie->sound.empty()) {
        CloseSound(movie);
        return;
    }
    while (movie->sound.size() < ADX_HEADER_SIZE && ReadPacket(movie)) {
    }
    const char* error = Adx_ReadHeader(movie->sound.data(), movie->sound.size(), &movie->info);
    if (!error && movie->info.isScrambled) {
        error = "it's scrambled";
    } else if (!error && movie->info.rate != Ps2Host::kSoundRate) {
        error = "it has a rate that isn't supported";
    }
    const size_t offset = error ? 0 : static_cast<size_t>(movie->info.dataOffset);
    while (movie->sound.size() < offset && ReadPacket(movie)) {
    }
    if (!error && movie->sound.size() < offset) {
        error = "it ends too early";
    }
    if (error) {
        SDL_LogError(SDL_LOG_CATEGORY_APPLICATION, "A movie plays without its sound: %s", error);
        CloseSound(movie);
        return;
    }
    movie->sound.erase(movie->sound.begin(), movie->sound.begin() + static_cast<std::ptrdiff_t>(offset));
    const AdxKey key = {};
    movie->state = Adx_Start(&movie->info, &key);
    movie->stream = Ps2Host::OpenSoundStream(movie->info.channels, kStreamLength);
    Ps2Host::PauseSoundStream(movie->stream, true);
    SetStreamVolume(movie->stream, movie->info.channels, movie->volume);
}

// Moves the time on by the vertical blanks since the last call, and puts it right if it's a picture or more away from
// the sound.
static void UpdateTime(Movie* movie) {
    const unsigned int vblanks = Ps2_VblankCount();
    const double elapsed = (vblanks - movie->vblanks) / vblankRate;
    movie->vblanks = vblanks;
    if (!movie->isStarted || movie->isPaused) {
        return;
    }
    movie->time += elapsed;
    if (!movie->stream) {
        return;
    }
    const int waiting = Ps2Host::GetSoundStreamLength(movie->stream);
    const double soundTime = static_cast<double>(movie->decoded - waiting) / Ps2Host::kSoundRate;
    if (soundTime == movie->soundTime) {
        movie->silence = waiting > 0 ? movie->silence + elapsed : 0;
        if (movie->silence > kMaxSilence) {
            CloseSound(movie);
        }
        return;
    }
    movie->soundTime = soundTime;
    movie->silence = 0;
    const double difference = soundTime - movie->time;
    movie->difference += (difference - movie->difference) / (std::abs(difference) > kMaxDifference ? 1 : 16);
    if (std::abs(movie->difference) * movie->picture.rate > movie->picture.ratePeriod) {
        movie->time += movie->difference;
        movie->difference = 0;
    }
}

static void UpdatePause(Movie* movie) {
    if (movie->stream) {
        Ps2Host::PauseSoundStream(movie->stream, movie->isPaused || !movie->isStarted);
    }
}

static void Update(Movie* movie) {
    if (movie->status == kStarting) {
        movie->video = Ps2Host::OpenMpegVideo();
        if (!DecodePicture(movie)) {
            Fail(movie, "it has no pictures");
            return;
        }
        OpenSound(movie);
        movie->status = kPlaying;
    }
    if (movie->status != kPlaying) {
        return;
    }
    UpdateTime(movie);
    DecodeSound(movie);
    if (movie->isOver && IsSoundOver(movie)) {
        Stop(movie);
        movie->status = kFinished;
    }
}

static void Destroy(Movie* movie) {
    Stop(movie);
    const auto freeNow = reinterpret_cast<void (*)(unsigned int, unsigned int)>(Ps2Host_GetFunction(freeMemory));
    freeNow(memoryObject, Ps2Host::AddressOf(movie->memory));
    *movie = Movie();
}

// Starts the library. a0 begins with how many vertical blanks there are in a second.
void func_003452D8(void* a0) {
    float rate;
    std::memcpy(&rate, a0, sizeof(rate));
    if (rate > 0) {
        vblankRate = rate;
    }
}

void mwPlyFinishSfdFx(void) {
    for (Movie& movie : movies) {
        if (movie.isUsed) {
            Destroy(&movie);
        }
    }
}

// Sets how to get memory and give it back. Both functions are called with a2 first, then the size or what they gave.
void mwPlySetMallocFn(void* a0, void* a1, void* a2) {
    allocateMemory = Ps2Host::AddressOf(a0);
    freeMemory = Ps2Host::AddressOf(a1);
    memoryObject = Ps2Host::AddressOf(a2);
}

// Which of the PS2's timers to go by. The port has its own way.
void mwPlySetTimerCh(int) {
}

// How much memory the library would like to work in. The port's gets what it needs itself.
int mwPlyCalcWorkCprmSfd(void*) {
    return 0;
}

// Makes a player that can do what the MovieLimits at a0 say. Returns null if it can't.
void* func_00343E28(void* a0) {
    MovieLimits limits;
    std::memcpy(&limits, a0, sizeof(limits));
    if (limits.layout != MOVIE_LAYOUT_COLUMNS || limits.pictures < 1 || limits.pictures > kMaxPictures ||
        limits.width < 1 || limits.height < 1 || allocateMemory == 0 || freeMemory == 0) {
        SDL_LogError(SDL_LOG_CATEGORY_APPLICATION, "The game asks for a kind of movie that isn't supported");
        return nullptr;
    }
    for (Movie& movie : movies) {
        if (movie.isUsed) {
            continue;
        }
        const int blocks = CountBlocks(limits.width, limits.height);
        const unsigned int size = static_cast<unsigned int>(limits.pictures * blocks * kBlockPixels) * 4;
        const auto allocate =
            reinterpret_cast<unsigned int (*)(unsigned int, unsigned int)>(Ps2Host_GetFunction(allocateMemory));
        const unsigned int memory = allocate(memoryObject, size);
        if (memory == 0) {
            SDL_LogError(SDL_LOG_CATEGORY_APPLICATION, "There's no memory for a movie");
            return nullptr;
        }
        movie.isUsed = true;
        movie.memory = static_cast<unsigned int*>(Ps2Host::PointerTo(memory));
        movie.pictureCount = limits.pictures;
        movie.blocksPerPicture = blocks;
        return Ps2Host::PointerTo(static_cast<unsigned int>(&movie - movies) + 1);
    }
    SDL_LogError(SDL_LOG_CATEGORY_APPLICATION, "The game has too many movies");
    return nullptr;
}

// Removes a player.
int Forward3443E0_3443C8(void* a0, int, int, int) {
    if (Movie* movie = Find(a0)) {
        Destroy(movie);
    }
    return 0;
}

// Plays file a2 of partition a1.
void mwPlyStartAfs(void* a0, int a1, int a2) {
    Movie* movie = Find(a0);
    if (!movie) {
        return;
    }
    Stop(movie);
    movie->partition = a1;
    movie->index = a2;
    movie->position = 0;
    movie->start = 0;
    movie->hasEnded = movie->isOver = false;
    movie->number = -1;
    movie->hasSound = true;
    movie->decoded = 0;
    movie->isStarted = false;
    movie->time = movie->soundTime = movie->difference = movie->silence = 0;
    movie->status = kStarting;
    if (!Cri_FindPartitionFile(a1, a2, &movie->file)) {
        Fail(movie, "it doesn't exist");
    }
}

// Stops a movie.
int Forward345EE0_345EC8(void* a0, int, int, int) {
    if (Movie* movie = Find(a0)) {
        Stop(movie);
    }
    return 0;
}

// Pauses a movie, or goes on with it if a1 is 0.
void func_00345F48(void* a0, int a1) {
    if (Movie* movie = Find(a0)) {
        UpdateTime(movie);
        movie->isPaused = a1 != 0;
        UpdatePause(movie);
    }
}

// Returns whether a movie is paused.
int func_00345B88(void* a0) {
    const Movie* movie = Find(a0);
    return movie && movie->isPaused;
}

int mwPlyGetStat(MwsfHn* a0) {
    const Movie* movie = Find(a0);
    return movie ? movie->status : kStopped;
}

// Sets the volume in tenths of a decibel.
void mwPlySetOutVol(void* a0, int a1) {
    if (Movie* movie = Find(a0)) {
        movie->volume = a1;
        if (movie->stream) {
            SetStreamVolume(movie->stream, movie->info.channels, a1);
        }
    }
}

// Goes on with every movie.
int Forward325F20_3466A8(void*, int, int, int) {
    for (Movie& movie : movies) {
        if (movie.isUsed) {
            Update(&movie);
        }
    }
    return 0;
}

// Gets the picture that's due, unless the game has had it already. Writes what it is to the MoviePicture at a2, and its
// id to a1. Returns 0 if there's none. The game keeps the picture until it calls mwPlyRelFrm.
int func_003447A8(void* a0, void* a1, void* a2) {
    MoviePicture* result = static_cast<MoviePicture*>(a2);
    *result = MoviePicture();
    result->id = -1;
    *static_cast<int*>(a1) = -1;
    Movie* movie = Find(a0);
    if (!movie || movie->status != kPlaying) {
        return 0;
    }
    // A picture is due up to one vertical blank ahead of its time, as on the PS2.
    UpdateTime(movie);
    const Ps2Host::MpegPicture& picture = movie->picture;
    const int due = static_cast<int>((movie->time + 1 / vblankRate) * picture.rate / picture.ratePeriod);
    while (movie->number < due && DecodePicture(movie)) {
    }
    int place = 0;
    while (place < movie->pictureCount && movie->isHeld[place]) {
        place++;
    }
    if (movie->isTaken || place == movie->pictureCount) {
        return 0;
    }
    if (CountBlocks(picture.width, picture.height) > movie->blocksPerPicture) {
        Fail(movie, "its pictures are too large");
        return 0;
    }
    unsigned int* const pixels = movie->memory + static_cast<ptrdiff_t>(place) * movie->blocksPerPicture * kBlockPixels;
    unsigned int* block = pixels;
    for (int x = 0; x < picture.width; x += kBlockLength) {
        for (int y = 0; y < picture.height; y += kBlockLength) {
            Ps2Host::ConvertMpegBlock(picture, x / kBlockLength, y / kBlockLength, block);
            block += kBlockPixels;
        }
    }
    movie->isTaken = true;
    movie->isHeld[place] = true;
    if (!movie->isStarted) {
        movie->isStarted = true;
        UpdatePause(movie);
    }
    result->address = Ps2Host::AddressOf(pixels);
    result->id = place;
    result->width = picture.width;
    result->height = picture.height;
    result->number = movie->number;
    *static_cast<int*>(a1) = place;
    return 1;
}

// Gives a picture back.
int mwPlyRelFrm(void* a0, int a1) {
    Movie* movie = Find(a0);
    if (movie && a1 >= 0 && a1 < movie->pictureCount) {
        movie->isHeld[a1] = false;
    }
    return 0;
}
