#pragma once

#include <cstdint>
#include <memory>
#include <string>

struct SDL_IOStream;
struct SDL_Mutex;

namespace Files {

// Part of a file, in bytes.
struct Range {
    uint64_t offset = 0;
    uint64_t size = 0;
};

// A file that can only be read. Several threads can read one at the same time.
class File {
  public:
    // Returns null, after setting error, if the file can't be opened.
    static std::unique_ptr<File> Open(const std::string& path, std::string* error);

    // Opens a part of a file as one of its own. Returns null, after setting error, if
    // the file doesn't have it.
    static std::unique_ptr<File> OpenPart(const std::string& path, Range part, std::string* error);
    ~File();
    File(const File&) = delete;
    File& operator=(const File&) = delete;

    uint64_t Size() const {
        return mSize;
    }

    // Reads exactly size bytes, or returns false.
    bool Read(uint64_t offset, void* buffer, size_t size) const;

  private:
    File() = default;

    SDL_IOStream* mStream = nullptr;
    SDL_Mutex* mMutex = nullptr;
    uint64_t mStart = 0;
    uint64_t mSize = 0;
};

inline uint32_t ReadLe32(const unsigned char* p) {
    return p[0] | static_cast<uint32_t>(p[1]) << 8 | static_cast<uint32_t>(p[2]) << 16 |
           static_cast<uint32_t>(p[3]) << 24;
}

} // namespace Files
