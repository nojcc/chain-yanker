#pragma once

#include <string>
#include <vector>

#include "files/file.h"

// GODHAND.FST, which gives the files in _DATA.AFS their names.
//
// It starts with "FST\0", the version (the float 1.0), the offset of the names
// and the offset of the entries. Each entry is 12 bytes:
//
//   0  1 for a folder, 2 for a file, 3 for the end of a folder
//   1  a file's size in units of 16 bytes, rounded up: the high byte, then the
//      low 16 bits
//   4  offset of the name
//   8  a file's number in the archive, or where a folder's entries start,
//      counted from the first entry
//
// The first entries are the top folder's.
namespace Files {

struct NamedFile {
    std::string path; // folders are separated by '/'
    uint32_t index;
};

// Returns false, after setting error, if the data isn't a valid file list.
// Every path it accepts is relative and stays inside the folder it's added to.
bool ParseFileList(const std::vector<unsigned char>& data, std::vector<NamedFile>* files, std::string* error);

} // namespace Files
