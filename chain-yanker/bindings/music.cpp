// CRI's player for ADX (ADXT), as far as the game uses it for music: one file from a
// partition at a time for each handle, with one or two channels.
//
// The PS2 reads and decodes in the background. Here Forward33F690_325DD8 does it, which the
// game calls each frame, so the sound's own thread never waits for the disc.
#include "bindings/music.h"

#include <algorithm>
#include <cmath>
#include <cstring>

#include <SDL3/SDL_log.h>

#include "bindings/adx.h"
#include "bindings/cri.h"
#include "ps2host/audio.h"

namespace {

constexpr int kMaxPlayers = 16;

// How far ahead to decode, in samples: about 1.4 seconds. The game's frames can be late by that.
constexpr int kStreamLength = 65536;

// Blocks of each channel to read at a time.
constexpr int kReadLength = 64;

constexpr uint32_t kKeyTable = 0x00456080; // in the game's program

enum Status { kStopped = 0, kStarting = 1, kPlaying = 3, kFinished = 5, kFailed = 6 };

struct Player {
    bool isUsed;
    int maxChannels;
    Status status;
    bool repeats = true;
    bool isPaused;
    float volume = 1;
    Ps2Host::SoundStream* stream;
    GameFile file;
    AdxInfo info;
    AdxState state, loopState;
    int position; // the next sample to decode
    bool isDecoded;
};

Player players[kMaxPlayers];
AdxKey key;

} // namespace

// A handle is the player's place, counted from 1.
static Player* Find(int handle) {
    return handle >= 1 && handle <= kMaxPlayers && players[handle - 1].isUsed ? &players[handle - 1] : nullptr;
}

static void Stop(Player* player) {
    if (player->stream) {
        Ps2Host::CloseSoundStream(player->stream);
        player->stream = nullptr;
    }
    player->status = kStopped;
}

static void ApplyVolume(Player* player) {
    if (!player->stream) {
        return;
    }
    if (player->info.channels == 1) {
        Ps2Host::SetSoundStreamVolume(player->stream, 0, player->volume, player->volume);
    } else {
        Ps2Host::SetSoundStreamVolume(player->stream, 0, player->volume, 0);
        Ps2Host::SetSoundStreamVolume(player->stream, 1, 0, player->volume);
    }
}

// Reads and decodes the next blocks. Returns false if it can't go on.
static bool Decode(Player* player) {
    const AdxInfo& info = player->info;
    const bool repeats = info.hasLoop && player->repeats;
    int end = repeats ? info.loopEnd : info.length;
    if (info.hasLoop && player->position == info.loopStart) {
        player->loopState = player->state;
    }
    // Stops at the start of the loop, to keep the state there.
    if (info.hasLoop && player->position < info.loopStart) {
        end = info.loopStart;
    }
    const int left = end - player->position;
    const int blocks = std::min(kReadLength, (left + ADX_BLOCK_LENGTH - 1) / ADX_BLOCK_LENGTH);
    unsigned char data[kReadLength * ADX_BLOCK_SIZE * ADX_MAX_CHANNELS];
    short samples[kReadLength * ADX_BLOCK_LENGTH * ADX_MAX_CHANNELS];
    const size_t size = static_cast<size_t>(ADX_BLOCK_SIZE) * info.channels;
    if (!Copy_ReadGameFile(&player->file, info.dataOffset + player->position / ADX_BLOCK_LENGTH * size, data,
                           blocks * size)) {
        return false;
    }
    if (Adx_Decode(&info, &key, &player->state, data, blocks, samples) != blocks) {
        SDL_LogError(SDL_LOG_CATEGORY_APPLICATION, "A piece of music ends too early");
        return false;
    }
    const int count = std::min(blocks * ADX_BLOCK_LENGTH, left);
    Ps2Host::WriteSoundStream(player->stream, samples, count);
    player->position += count;
    if (repeats && player->position == info.loopEnd) {
        player->position = info.loopStart;
        player->state = player->loopState;
    } else if (player->position >= info.length) {
        player->isDecoded = true;
    }
    return true;
}

static void Update(Player* player) {
    if (player->status != kStarting && player->status != kPlaying) {
        return;
    }
    while (!player->isDecoded &&
           kStreamLength - Ps2Host::GetSoundStreamLength(player->stream) >= kReadLength * ADX_BLOCK_LENGTH) {
        if (!Decode(player)) {
            Stop(player);
            player->status = kFailed;
            return;
        }
    }
    player->status = kPlaying;
    if (player->isDecoded && Ps2Host::GetSoundStreamLength(player->stream) == 0) {
        Stop(player);
        player->status = kFinished;
    }
}

static const char* Start(Player* player) {
    unsigned char header[ADX_HEADER_SIZE];
    if (!Copy_ReadGameFile(&player->file, 0, header, sizeof(header))) {
        return "it can't be read";
    }
    if (const char* error = Adx_ReadHeader(header, sizeof(header), &player->info)) {
        return error;
    }
    if (player->info.channels > player->maxChannels) {
        return "it has too many channels";
    }
    if (player->info.rate != Ps2Host::kSoundRate) {
        return "it has a rate that isn't supported";
    }
    player->stream = Ps2Host::OpenSoundStream(player->info.channels, kStreamLength);
    Ps2Host::PauseSoundStream(player->stream, player->isPaused);
    ApplyVolume(player);
    player->state = player->loopState = Adx_Start(&player->info, &key);
    player->position = 0;
    player->isDecoded = false;
    player->status = kStarting;
    return nullptr;
}

// ADXT_Create: makes a player for up to a0 channels. The library works in the memory at a1.
// The port has its own, so it leaves that alone.
int func_00329438(int a0, void*, int) {
    for (Player& player : players) {
        if (!player.isUsed) {
            player = Player();
            player.isUsed = true;
            player.maxChannels = a0;
            return static_cast<int>(&player - players) + 1;
        }
    }
    SDL_LogError(SDL_LOG_CATEGORY_APPLICATION, "The game has too many pieces of music");
    return 0;
}

// The same for one channel.
int func_003297A8(void* a0, int a1) {
    return func_00329438(1, a0, a1);
}

void ADXT_Destroy(int a0) {
    if (Player* player = Find(a0)) {
        Stop(player);
        player->isUsed = false;
    }
}

// ADXT_StartAfs: plays file a2 of partition a1.
void func_0032BB48(int a0, int a1, int a2) {
    Player* player = Find(a0);
    if (!player) {
        return;
    }
    Stop(player);
    const char* error = Cri_FindPartitionFile(a1, a2, &player->file) ? Start(player) : "it doesn't exist";
    if (error) {
        SDL_LogError(SDL_LOG_CATEGORY_APPLICATION, "Can't play file %d of partition %d: %s", a2, a1, error);
        player->status = kFailed;
    }
}

void ADXT_Stop(int a0) {
    if (Player* player = Find(a0)) {
        Stop(player);
    }
}

// ADXT_Pause
void func_0032B300(int a0, int a1) {
    if (Player* player = Find(a0)) {
        player->isPaused = a1 != 0;
        if (player->stream) {
            Ps2Host::PauseSoundStream(player->stream, player->isPaused);
        }
    }
}

// ADXT_SetLpFlg: whether to go back at the end of a file's loop.
void func_0032B188(int a0, int a1) {
    if (Player* player = Find(a0)) {
        player->repeats = a1 != 0;
    }
}

// Sets the volume in tenths of a decibel: 0 is as loud as the file, and less is quieter.
void ADXT_SetOutVol(int a0, int a1) {
    if (Player* player = Find(a0)) {
        player->volume = std::pow(10.0f, static_cast<float>(std::min(a1, 0)) / 200);
        ApplyVolume(player);
    }
}

// When to read more from the disc. The port has its own way.
void ADXT_SetReloadTime(int, int, int, float) {
}

// ADXT_GetStat
int GuardedCall_00329FD0_329F98(int a0) {
    const Player* player = Find(a0);
    return player ? player->status : -1;
}

// ADXMNG_CallMainServerFunctions: goes on with everything that plays.
int Forward33F690_325DD8(int) {
    for (Player& player : players) {
        if (player.isUsed) {
            Update(&player);
        }
    }
    return 0;
}

// ADXT_SetKeyString: works out what unscrambles the music from this word and a table in the
// player's copy of the program. Nothing writes either out.
void func_0032BAF0(const char* a0) {
    short table[ADX_TABLE_LENGTH];
    const void* data = Copy_GetProgramData(kKeyTable, sizeof(table));
    if (!data) {
        SDL_LogError(SDL_LOG_CATEGORY_APPLICATION, "The game's program doesn't have the table for its music");
        return;
    }
    // The program and every system the port runs on are little-endian.
    std::memcpy(table, data, sizeof(table));
    key = Adx_MakeKey(a0, table);
}
