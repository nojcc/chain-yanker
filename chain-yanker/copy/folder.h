#pragma once

#include <memory>
#include <string>
#include <vector>

#include "copy/file.h"
#include "copy/file_list.h"
#include "copy/program.h"

namespace Files {

// The files in the folder of the player's copy of the game. Only the top level
// is used, because the game reads nothing else there.
struct Game {
    struct Entry {
        std::string name;
        std::unique_ptr<File> file;
    };
    std::vector<Entry> files;

    // _DATA.AFS, and the names that GODHAND.FST gives its files.
    const File* archive = nullptr;
    std::vector<Range> archiveFiles;
    std::vector<NamedFile> names;

    // SLUS_215.03, the game's executable.
    Program program;

    // Returns null if there is no such file. Case doesn't matter.
    const File* Find(const std::string& name) const;
};

// Returns null, after setting error, if the folder doesn't have the game's files
// or they're damaged.
std::unique_ptr<Game> LoadGame(const std::string& folder, std::string* error);

} // namespace Files
