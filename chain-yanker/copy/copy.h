#pragma once

#include <string>

// Where the player's copy of the game is, and opening it.
namespace Copy {

// The settings file used unless another one is chosen.
std::string DefaultConfigPath();

// Saves the game's folder in the settings file, after checking that it has the
// game's files. Returns false, after setting error, if it doesn't.
bool SaveGameFolder(const std::string& folder, const std::string& configPath, std::string* error);

// Finds a setting, whose value is empty if it isn't set. Returns false, after
// setting error, if the settings file can't be read.
bool FindSetting(const std::string& name, const std::string& configPath, std::string* value, std::string* error);

// Returns the game's folder: the one given, or if that's empty, the one in the
// settings file. Returns an empty string, after setting error, if neither is set.
std::string FindGameFolder(const std::string& given, const std::string& configPath, std::string* error);

// Opens the game's files. Returns false, after setting error, if the folder
// doesn't have them or they're damaged.
bool OpenGame(const std::string& folder, std::string* error);

// Files found before this can't be used after it.
void CloseGame();

} // namespace Copy
