// Lists and extracts the files in the player's copy of the game.
#include <algorithm>
#include <cctype>
#include <cstdio>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <string>
#include <vector>

#include <SDL3/SDL.h>
#include <SDL3/SDL_main.h>

#include "copy/afs.h"
#include "copy/copy.h"
#include "copy/folder.h"

struct ListedFile {
    uint32_t index;
    std::string name;
    Files::Range range;
};

static int Usage(const char* program) {
    std::fprintf(stderr,
                 "Usage: %s [OPTIONS] list [PATTERN...]\n"
                 "       %s [OPTIONS] extract FOLDER [PATTERN...]\n"
                 "Lists the files in the game's archive, or copies them to a folder.\n"
                 "A pattern is a name or a number. In a name, * stands for any characters and ? for one.\n"
                 "  --game FOLDER   use this copy of the game instead of the saved one\n"
                 "  --config FILE   use this settings file\n"
                 "  --archive FILE  read this AFS archive, whose files have no names, instead of the game's\n",
                 program, program);
    return 2;
}

static int Fail(const std::string& error) {
    std::fprintf(stderr, "error: %s\n", error.c_str());
    return 1;
}

static std::filesystem::path ToPath(const std::string& text) {
    return std::filesystem::path(std::u8string(text.begin(), text.end()));
}

static bool Matches(const char* pattern, const char* text) {
    for (; *pattern; pattern++, text++) {
        if (*pattern == '*') {
            while (pattern[1] == '*') {
                pattern++;
            }
            for (;; text++) {
                if (Matches(pattern + 1, text)) {
                    return true;
                }
                if (!*text) {
                    return false;
                }
            }
        }
        if (!*text || (*pattern != '?' && std::tolower(static_cast<unsigned char>(*pattern)) !=
                                              std::tolower(static_cast<unsigned char>(*text)))) {
            return false;
        }
    }
    return !*text;
}

// Keeps the files that match a pattern. Returns false if a pattern matches none.
static bool Select(const std::vector<std::string>& patterns, std::vector<ListedFile>* files, std::string* error) {
    std::vector<bool> keep(files->size(), patterns.empty());
    for (const std::string& pattern : patterns) {
        bool matched = false;
        for (size_t i = 0; i < files->size(); i++) {
            const ListedFile& file = (*files)[i];
            if (std::to_string(file.index) == pattern || Matches(pattern.c_str(), file.name.c_str())) {
                keep[i] = matched = true;
            }
        }
        if (!matched) {
            *error = "No file matches " + pattern + ".";
            return false;
        }
    }
    std::vector<ListedFile> kept;
    for (size_t i = 0; i < files->size(); i++) {
        if (keep[i]) {
            kept.push_back((*files)[i]);
        }
    }
    *files = std::move(kept);
    return true;
}

static std::string UnnamedFile(uint32_t index) {
    char name[32];
    std::snprintf(name, sizeof(name), "unnamed-%05u", static_cast<unsigned>(index));
    return name;
}

// The game's files must never end up in a repository.
static bool IsInRepository(std::filesystem::path folder) {
    for (;; folder = folder.parent_path()) {
        std::error_code ignored;
        if (std::filesystem::exists(folder / ".git", ignored)) {
            return true;
        }
        if (folder == folder.parent_path()) {
            return false;
        }
    }
}

static bool CopyFile(const Files::File& archive, const ListedFile& file, const std::filesystem::path& target,
                     std::string* error) {
    std::error_code failure;
    if (std::filesystem::exists(std::filesystem::symlink_status(target, failure))) {
        *error = file.name + " is already in the folder. Nothing is overwritten.";
        return false;
    }
    std::filesystem::create_directories(target.parent_path(), failure);
    std::ofstream out(target, std::ios::binary);
    std::vector<char> buffer(1 << 20);
    for (uint64_t done = 0; out && done < file.range.size;) {
        const size_t count = static_cast<size_t>(std::min<uint64_t>(buffer.size(), file.range.size - done));
        if (!archive.Read(file.range.offset + done, buffer.data(), count)) {
            *error = "Can't read " + file.name + " from the archive.";
            return false;
        }
        out.write(buffer.data(), static_cast<std::streamsize>(count));
        done += count;
    }
    out.close();
    if (!out) {
        *error = "Can't write " + file.name + ".";
        return false;
    }
    return true;
}

static int Extract(const Files::File& archive, const std::vector<ListedFile>& files, const std::string& folder) {
    std::error_code failure;
    const std::filesystem::path target = std::filesystem::weakly_canonical(ToPath(folder), failure);
    if (failure) {
        return Fail("Can't use the folder " + folder + ": " + failure.message());
    }
    if (IsInRepository(target)) {
        return Fail(folder + " is inside a git repository. The game's files must never be committed, so choose a "
                             "folder outside it.");
    }
    uint64_t bytes = 0;
    for (const ListedFile& file : files) {
        std::string error;
        if (!CopyFile(archive, file, target / ToPath(file.name), &error)) {
            return Fail(error);
        }
        bytes += file.range.size;
    }
    std::printf("Extracted %zu files (%llu bytes).\n", files.size(), static_cast<unsigned long long>(bytes));
    return 0;
}

int main(int argc, char** argv) {
    std::string game, config, archivePath;
    int i = 1;
    for (; i + 1 < argc && std::strncmp(argv[i], "--", 2) == 0; i += 2) {
        if (std::strcmp(argv[i], "--game") == 0) {
            game = argv[i + 1];
        } else if (std::strcmp(argv[i], "--config") == 0) {
            config = argv[i + 1];
        } else if (std::strcmp(argv[i], "--archive") == 0) {
            archivePath = argv[i + 1];
        } else {
            return Usage(argv[0]);
        }
    }
    const std::string command = i < argc ? argv[i++] : "";
    const bool extract = command == "extract";
    if ((!extract && command != "list") || (extract && i == argc)) {
        return Usage(argv[0]);
    }
    const std::string folder = extract ? argv[i++] : "";
    const std::vector<std::string> patterns(argv + i, argv + argc);

    std::string error;
    std::unique_ptr<Files::File> file;
    std::unique_ptr<Files::Game> loaded;
    const Files::File* archive;
    std::vector<Files::Range> ranges;
    std::vector<Files::NamedFile> names;
    if (!archivePath.empty()) {
        file = Files::File::Open(archivePath, &error);
        if (!file) {
            return Fail(error);
        }
        if (!Files::ReadAfs(*file, {0, file->Size()}, &ranges, &error)) {
            return Fail(archivePath + " can't be used: " + error + ".");
        }
        archive = file.get();
    } else {
        game = Copy::FindGameFolder(game, config.empty() ? Copy::DefaultConfigPath() : config, &error);
        if (game.empty()) {
            return Fail(error + " Use --game FOLDER, or save it with chain-yanker --set-game FOLDER.");
        }
        loaded = Files::LoadGame(game, &error);
        if (!loaded) {
            return Fail(error);
        }
        archive = loaded->archive;
        ranges = loaded->archiveFiles;
        names = loaded->names;
    }

    std::vector<ListedFile> files;
    for (uint32_t index = 0; index < ranges.size(); index++) {
        files.push_back({index, "", ranges[index]});
    }
    for (const Files::NamedFile& named : names) {
        files[named.index].name = named.path;
    }
    for (ListedFile& listed : files) {
        if (listed.name.empty()) {
            listed.name = UnnamedFile(listed.index);
        }
    }
    if (!Select(patterns, &files, &error)) {
        return Fail(error);
    }
    if (extract) {
        return Extract(*archive, files, folder);
    }
    for (const ListedFile& listed : files) {
        std::printf("%5u %10llu  %s\n", static_cast<unsigned>(listed.index),
                    static_cast<unsigned long long>(listed.range.size), listed.name.c_str());
    }
    return 0;
}
