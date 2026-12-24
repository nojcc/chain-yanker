#pragma once

#include <string>
#include <vector>

#include "files/file.h"

// CRI's AFS archive: "AFS\0", the number of files, then the offset and size of
// each file. All numbers are 32-bit little-endian, and offsets count from the
// start of the archive. An archive has no names for its files in this table, so
// they're found by number. An archive can hold others.
namespace Files {

// Reads the table of the archive in the given part of a file, and sets files to
// where each of its files is, counted from the start of the whole file. Returns
// false, after setting error, if it isn't a complete archive.
bool ReadAfs(const File& file, Range archive, std::vector<Range>* files, std::string* error);

} // namespace Files
