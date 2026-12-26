#include "copy/folder.h"

#include <algorithm>
#include <iterator>

#include <SDL3/SDL.h>

#include "copy/afs.h"
#include "copy/copy.h"
#include "copy/disc.h"
#include "copy/files.h"

static constexpr const char* kArchive = "_DATA.AFS";
static constexpr const char* kFileList = "GODHAND.FST";
static constexpr const char* kProgram = "SLUS_215.03";
static constexpr const char* kNeeded[] = {kArchive, kFileList, kProgram};

struct GameArchive {
    const Files::File* file;
    std::vector<Files::Range> files;
};

static std::unique_ptr<Files::Game> sGame;

namespace Files {

const File* Game::Find(const std::string& name) const {
    for (const Entry& entry : files) {
        if (SDL_strcasecmp(entry.name.c_str(), name.c_str()) == 0) {
            return entry.file.get();
        }
    }
    return nullptr;
}

static SDL_EnumerationResult SDLCALL AddName(void* names, const char*, const char* name) {
    static_cast<std::vector<std::string>*>(names)->push_back(name);
    return SDL_ENUM_CONTINUE;
}

static std::string Join(const std::string& folder, const std::string& name) {
    const bool separated = !folder.empty() && (folder.back() == '/' || folder.back() == '\\');
    return separated ? folder + name : folder + "/" + name;
}

static bool IsNeeded(const std::string& name) {
    return std::any_of(std::begin(kNeeded), std::end(kNeeded),
                       [&](const char* needed) { return SDL_strcasecmp(name.c_str(), needed) == 0; });
}

// Adds a file to the game. One that couldn't be opened is left out, unless the port needs it.
static bool AddFile(const std::string& name, std::unique_ptr<File> file, Game* game) {
    if (file) {
        game->files.push_back({name, std::move(file)});
        return true;
    }
    return !IsNeeded(name);
}

static bool OpenFolder(const std::string& folder, Game* game, std::string* error) {
    std::vector<std::string> names;
    if (!SDL_EnumerateDirectory(folder.c_str(), AddName, &names)) {
        *error = "Can't read the folder " + folder + ": " + SDL_GetError();
        return false;
    }
    for (const std::string& name : names) {
        const std::string path = Join(folder, name);
        SDL_PathInfo info;
        if (SDL_GetPathInfo(path.c_str(), &info) && info.type == SDL_PATHTYPE_FILE &&
            !AddFile(name, File::Open(path, error), game)) {
            return false;
        }
    }
    return true;
}

static bool OpenImage(const std::string& path, Game* game, std::string* error) {
    const std::unique_ptr<File> image = File::Open(path, error);
    if (!image) {
        return false;
    }
    std::vector<DiscFile> files;
    std::string why;
    if (!ReadDisc(*image, &files, &why)) {
        *error = path + " can't be used: " + why + ".";
        return false;
    }
    return std::all_of(files.begin(), files.end(), [&](const DiscFile& file) {
        return AddFile(file.name, File::OpenPart(path, file.range, error), game);
    });
}

std::unique_ptr<Game> LoadGame(const std::string& path, std::string* error) {
    auto game = std::make_unique<Game>();
    SDL_PathInfo info;
    if (!SDL_GetPathInfo(path.c_str(), &info)) {
        *error = "There is no file or folder " + path + ".";
        return nullptr;
    }
    if (!(info.type == SDL_PATHTYPE_DIRECTORY ? OpenFolder : OpenImage)(path, game.get(), error)) {
        return nullptr;
    }
    std::string missing;
    for (const char* needed : kNeeded) {
        if (!game->Find(needed)) {
            missing += (missing.empty() ? "" : ", ") + std::string(needed);
        }
    }
    if (!missing.empty()) {
        *error = path + " doesn't contain " + missing + ".";
        return nullptr;
    }
    error->clear();

    std::string why;
    game->archive = game->Find(kArchive);
    if (!ReadAfs(*game->archive, {0, game->archive->Size()}, &game->archiveFiles, &why)) {
        *error = Join(path, kArchive) + " can't be used: " + why + ".";
        return nullptr;
    }
    const File* list = game->Find(kFileList);
    std::vector<unsigned char> data;
    if (list->Size() > 1 << 24) {
        why = "it's too large";
    } else {
        data.resize(static_cast<size_t>(list->Size()));
        if (!list->Read(0, data.data(), data.size())) {
            why = "it can't be read";
        } else if (ParseFileList(data, &game->names, &why)) {
            for (const NamedFile& file : game->names) {
                if (file.index >= game->archiveFiles.size()) {
                    why = "it lists files that " + std::string(kArchive) + " doesn't have";
                    break;
                }
            }
        }
    }
    if (!why.empty()) {
        *error = Join(path, kFileList) + " can't be used: " + why + ".";
        return nullptr;
    }
    if (!ReadProgram(*game->Find(kProgram), &game->program, &why)) {
        *error = Join(path, kProgram) + " can't be used: " + why + ".";
        return nullptr;
    }
    return game;
}

} // namespace Files

bool Copy::OpenGame(const std::string& path, std::string* error) {
    CloseGame();
    sGame = Files::LoadGame(path, error);
    return sGame != nullptr;
}

void Copy::CloseGame() {
    sGame.reset();
}

int Copy_FindGameFile(const char* name, GameFile* file) {
    const Files::File* found = sGame && name ? sGame->Find(name) : nullptr;
    if (!found) {
        return 0;
    }
    *file = {found, 0, found->Size()};
    return 1;
}

int Copy_ReadGameFile(const GameFile* file, uint64_t offset, void* buffer, size_t size) {
    size_t inside = 0;
    if (offset < file->size) {
        inside = static_cast<size_t>(SDL_min(static_cast<uint64_t>(size), file->size - offset));
    }
    if (inside > 0 && !static_cast<const Files::File*>(file->container)->Read(file->offset + offset, buffer, inside)) {
        SDL_LogError(SDL_LOG_CATEGORY_APPLICATION, "Can't read the game's files: %s", SDL_GetError());
        return 0;
    }
    SDL_memset(static_cast<char*>(buffer) + inside, 0, size - inside);
    return 1;
}

const void* Copy_GetProgramData(uint32_t address, uint32_t size) {
    return sGame ? sGame->program.Find(address, size) : nullptr;
}

int Copy_ReadProgramData(uint32_t address, void* to, uint32_t size) {
    const void* data = Copy_GetProgramData(address, size);
    if (data == nullptr) {
        return 0;
    }
    std::memcpy(to, data, size);
    return 1;
}

GameArchive* Copy_OpenArchive(const GameFile* file) {
    auto archive = std::make_unique<GameArchive>();
    std::string error;
    archive->file = static_cast<const Files::File*>(file->container);
    if (!Files::ReadAfs(*archive->file, {file->offset, file->size}, &archive->files, &error)) {
        SDL_LogError(SDL_LOG_CATEGORY_APPLICATION, "Can't open an archive: %s", error.c_str());
        return nullptr;
    }
    return archive.release();
}

void Copy_CloseArchive(GameArchive* archive) {
    delete archive;
}

int Copy_FindArchiveFile(const GameArchive* archive, int index, GameFile* file) {
    if (index < 0 || static_cast<size_t>(index) >= archive->files.size()) {
        return 0;
    }
    const Files::Range& range = archive->files[index];
    *file = {archive->file, range.offset, range.size};
    return 1;
}
