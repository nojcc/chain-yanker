#include "copy/disc.h"

#include <cstring>

namespace Files {

static constexpr uint64_t kSector = 2048;

// In a sector that describes the disc.
enum { DESCRIPTOR_FOLDER = 156, FIRST_DESCRIPTOR = 16, LAST_DESCRIPTOR = 100 };

// In an entry of a folder. Numbers are there twice, first as little-endian.
enum {
    ENTRY_LENGTH = 0,
    ENTRY_SECTOR = 2,
    ENTRY_SIZE = 10,
    ENTRY_FLAGS = 25,
    ENTRY_GAPS = 26, // two bytes that aren't 0 for a file with gaps
    ENTRY_NAME_LENGTH = 32,
    ENTRY_NAME = 33,
};
enum { FLAG_FOLDER = 2, FLAG_ASSOCIATED = 4, FLAG_CONTINUES = 0x80 };

static Range GetRange(const unsigned char* entry) {
    return {ReadLe32(entry + ENTRY_SECTOR) * kSector, ReadLe32(entry + ENTRY_SIZE)};
}

// Finds the outermost folder.
static bool FindFolder(const File& image, Range* folder) {
    unsigned char sector[kSector];
    for (uint64_t i = FIRST_DESCRIPTOR; i <= LAST_DESCRIPTOR; i++) {
        if (!image.Read(i * kSector, sector, kSector) || std::memcmp(&sector[1], "CD001", 5) != 0) {
            return false;
        }
        if (sector[0] == 1) {
            *folder = GetRange(&sector[DESCRIPTOR_FOLDER]);
            return true;
        }
    }
    return false;
}

bool ReadDisc(const File& image, std::vector<DiscFile>* files, std::string* error) {
    files->clear();
    Range folder;
    if (!FindFolder(image, &folder)) {
        *error = "it isn't a disc image that the port can read, which is usually an .iso file";
        return false;
    }
    if (folder.size > 1 << 20) {
        *error = "its list of files is damaged";
        return false;
    }
    for (uint64_t offset = 0; offset < folder.size; offset += kSector) {
        unsigned char sector[kSector];
        if (!image.Read(folder.offset + offset, sector, kSector)) {
            *error = "it's incomplete";
            files->clear();
            return false;
        }
        // An entry never goes on in the next sector. A length of 0 says that no other fits.
        for (size_t start = 0; start < kSector && sector[start] != 0; start += sector[start]) {
            const unsigned char* entry = &sector[start];
            const size_t length = entry[ENTRY_LENGTH];
            if (start + length > kSector || length <= ENTRY_NAME || ENTRY_NAME + entry[ENTRY_NAME_LENGTH] > length) {
                *error = "its list of files is damaged";
                files->clear();
                return false;
            }
            // Folders and files in several pieces are left out.
            if ((entry[ENTRY_FLAGS] & (FLAG_FOLDER | FLAG_ASSOCIATED | FLAG_CONTINUES)) != 0 ||
                entry[ENTRY_GAPS] != 0 || entry[ENTRY_GAPS + 1] != 0) {
                continue;
            }
            std::string name(reinterpret_cast<const char*>(&entry[ENTRY_NAME]), entry[ENTRY_NAME_LENGTH]);
            name = name.substr(0, name.find(';'));
            if (!name.empty() && name.back() == '.') { // it has no extension
                name.pop_back();
            }
            files->push_back({name, GetRange(entry)});
        }
    }
    return true;
}

} // namespace Files
