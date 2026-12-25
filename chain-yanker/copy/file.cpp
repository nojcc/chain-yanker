#include "copy/file.h"

#include <SDL3/SDL.h>

namespace Files {

std::unique_ptr<File> File::Open(const std::string& path, std::string* error) {
    std::unique_ptr<File> file(new File);
    file->mStream = SDL_IOFromFile(path.c_str(), "rb");
    const Sint64 size = file->mStream ? SDL_GetIOSize(file->mStream) : -1;
    if (size < 0) {
        *error = "Can't open " + path + ": " + SDL_GetError();
        return nullptr;
    }
    file->mSize = static_cast<uint64_t>(size);
    file->mMutex = SDL_CreateMutex();
    return file;
}

std::unique_ptr<File> File::OpenPart(const std::string& path, Range part, std::string* error) {
    std::unique_ptr<File> file = Open(path, error);
    if (file && (part.offset > file->mSize || part.size > file->mSize - part.offset)) {
        *error = path + " is incomplete.";
        return nullptr;
    }
    if (file) {
        file->mStart = part.offset;
        file->mSize = part.size;
    }
    return file;
}

File::~File() {
    if (mStream) {
        SDL_CloseIO(mStream);
    }
    SDL_DestroyMutex(mMutex);
}

bool File::Read(uint64_t offset, void* buffer, size_t size) const {
    if (offset > mSize || size > mSize - offset) {
        return false;
    }
    SDL_LockMutex(mMutex);
    bool done = SDL_SeekIO(mStream, static_cast<Sint64>(mStart + offset), SDL_IO_SEEK_SET) >= 0;
    for (size_t total = 0; done && total < size;) {
        const size_t count = SDL_ReadIO(mStream, static_cast<char*>(buffer) + total, size - total);
        total += count;
        done = count > 0;
    }
    SDL_UnlockMutex(mMutex);
    return done;
}

} // namespace Files
