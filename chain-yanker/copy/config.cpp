// The settings file. Each line is "name = value", and lines that start with '#'
// are comments. "game" is the folder of the player's copy, and the program has more.
#include <filesystem>
#include <sstream>
#include <string>
#include <vector>

#include <SDL3/SDL.h>

#include "copy/copy.h"
#include "copy/folder.h"

static constexpr const char* kGame = "game";

static std::string Trim(const std::string& text) {
    const size_t start = text.find_first_not_of(" \t\r");
    return start == std::string::npos ? "" : text.substr(start, text.find_last_not_of(" \t\r") - start + 1);
}

// Returns false if the line isn't a setting.
static bool ParseLine(const std::string& line, std::string* name, std::string* value) {
    const size_t equals = line.find('=');
    if (equals == std::string::npos || Trim(line)[0] == '#') {
        return false;
    }
    *name = Trim(line.substr(0, equals));
    *value = Trim(line.substr(equals + 1));
    return true;
}

// A file that doesn't exist has no lines.
static bool ReadLines(const std::string& path, std::vector<std::string>* lines, std::string* error) {
    if (!SDL_GetPathInfo(path.c_str(), nullptr)) {
        return true;
    }
    size_t size;
    char* data = static_cast<char*>(SDL_LoadFile(path.c_str(), &size));
    if (!data) {
        *error = "Can't read the settings in " + path + ": " + SDL_GetError();
        return false;
    }
    std::istringstream text(std::string(data, size));
    SDL_free(data);
    for (std::string line; std::getline(text, line);) {
        lines->push_back(line);
    }
    return true;
}

std::string Copy::DefaultConfigPath() {
    char* folder = SDL_GetPrefPath(nullptr, "chain-yanker");
    const std::string path = std::string(folder ? folder : "") + "chain-yanker.ini";
    SDL_free(folder);
    return path;
}

bool Copy::SaveGameFolder(const std::string& folder, const std::string& configPath, std::string* error) {
    if (!Files::LoadGame(folder, error)) {
        return false;
    }
    std::error_code failure;
    const std::filesystem::path absolute =
        std::filesystem::absolute(std::filesystem::path(std::u8string(folder.begin(), folder.end())), failure);
    if (failure) {
        *error = "Can't find the full path of " + folder + ": " + failure.message();
        return false;
    }
    const std::u8string full = absolute.lexically_normal().u8string();
    const std::string setting = std::string(kGame) + " = " + std::string(full.begin(), full.end());

    std::vector<std::string> lines;
    if (!ReadLines(configPath, &lines, error)) {
        return false;
    }
    std::string text;
    bool written = false;
    for (const std::string& line : lines) {
        std::string name, value;
        if (!ParseLine(line, &name, &value) || name != kGame) {
            text += line + "\n";
        } else if (!written) {
            text += setting + "\n";
            written = true;
        }
    }
    if (!written) {
        text += setting + "\n";
    }
    if (!SDL_SaveFile(configPath.c_str(), text.data(), text.size())) {
        *error = "Can't save the settings in " + configPath + ": " + SDL_GetError();
        return false;
    }
    return true;
}

bool Copy::FindSetting(const std::string& wanted, const std::string& configPath, std::string* value,
                       std::string* error) {
    std::vector<std::string> lines;
    if (!ReadLines(configPath, &lines, error)) {
        return false;
    }
    value->clear();
    for (const std::string& line : lines) {
        std::string name, found;
        if (value->empty() && ParseLine(line, &name, &found) && name == wanted) {
            *value = found;
        }
    }
    return true;
}

std::string Copy::FindGameFolder(const std::string& given, const std::string& configPath, std::string* error) {
    if (!given.empty()) {
        return given;
    }
    std::string value;
    if (FindSetting(kGame, configPath, &value, error) && value.empty()) {
        *error = "The folder with the game's files isn't set.";
    }
    return value;
}
