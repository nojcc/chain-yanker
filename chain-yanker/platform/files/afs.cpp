#include "files/afs.h"

#include <cstring>

namespace Files {

static constexpr uint64_t kHeaderSize = 8;
static constexpr uint64_t kEntrySize = 8;

// CRI's library refuses archives with more files.
static constexpr uint32_t kMaxFiles = 0x10000;

bool ReadAfs(const File& file, Range archive, std::vector<Range>* files, std::string* error) {
    files->clear();
    unsigned char header[kHeaderSize];
    if (archive.size < kHeaderSize || !file.Read(archive.offset, header, sizeof(header)) ||
        std::memcmp(header, "AFS", 4) != 0) {
        *error = "it isn't an AFS archive";
        return false;
    }
    const uint32_t count = ReadLe32(&header[4]);
    if (count > kMaxFiles) {
        *error = "it lists " + std::to_string(count) + " files, which is more than an AFS archive can hold";
        return false;
    }
    const uint64_t tableEnd = kHeaderSize + count * kEntrySize;
    std::vector<unsigned char> table(count * kEntrySize);
    if (tableEnd > archive.size || !file.Read(archive.offset + kHeaderSize, table.data(), table.size())) {
        *error = "it ends in the middle of its file table";
        return false;
    }
    std::vector<Range> found;
    found.reserve(count);
    for (uint32_t i = 0; i < count; i++) {
        const uint64_t offset = ReadLe32(&table[i * kEntrySize]);
        const uint64_t size = ReadLe32(&table[i * kEntrySize + 4]);
        if (size > 0 && offset < tableEnd) {
            *error = "file " + std::to_string(i) + " overlaps its file table";
            return false;
        }
        if (size > 0 && offset + size > archive.size) {
            *error = "it's incomplete: file " + std::to_string(i) + " ends after the archive does";
            return false;
        }
        found.push_back({archive.offset + offset, size});
    }
    *files = std::move(found);
    return true;
}

} // namespace Files
