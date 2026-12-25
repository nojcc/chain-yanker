#pragma once

#include <string>
#include <vector>

#include "copy/file.h"

// An image of a disc, sector by sector, in the format of ISO 9660 (also ECMA-119).
// Sectors have 2048 bytes. From the 17th on, each describes the disc, until one that
// ends the list. The first kind has the place of the outermost folder: a list of the
// files in it, with the sector that each starts in and its size.
namespace Files {

struct DiscFile {
    std::string name; // without the number of its version
    Range range;
};

// Sets files to the ones in the outermost folder of an image, which may end before
// they do if it's incomplete. Folders are left out. Returns false, after setting
// error, if it isn't an image or its list is damaged.
bool ReadDisc(const File& image, std::vector<DiscFile>* files, std::string* error);

} // namespace Files
