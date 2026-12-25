#include "ps2host/memory_card.h"

#include <algorithm>
#include <climits>
#include <cstring>
#include <string>
#include <vector>

#include <SDL3/SDL.h>

namespace Ps2Host {
namespace {

constexpr size_t kMaxNameLength = 31;
constexpr int kMaxOpenFiles = 3;
constexpr int kCardSize = 8001;          // in KB, of which an empty card uses one itself
constexpr const char* kUnsaved = "%new"; // the end of a file's name on the host until it's complete

// A place on a card: the names that lead to it from the outermost folder, which itself has none.
using Place = std::vector<std::string>;

struct Card {
    std::string folder; // on the host
    Place current;
    bool wasUsed;
    bool isUnformatted;
};
Card cards[kMemoryCards];

struct OpenFile {
    bool isOpen;
    int card;
    std::string path; // on the host
    std::vector<unsigned char> data;
    int position;
    bool isReadable;
    bool isWritable;
    bool isChanged; // what's on the host is older
};
OpenFile files[kMaxOpenFiles];

struct Details {
    enum { kNothing, kFile, kFolder } kind = kNothing;
    Sint64 size = 0;
    SDL_Time created = 0;
    SDL_Time modified = 0;
};

int Deny(const char* what, const std::string& path) {
    SDL_LogError(SDL_LOG_CATEGORY_SYSTEM, "Can't %s %s: %s", what, path.c_str(), SDL_GetError());
    return kMemoryCardDenied;
}

bool IsName(const std::string& name) {
    return !name.empty() && name.size() <= kMaxNameLength && name != "." && name != ".." &&
           std::none_of(name.begin(), name.end(),
                        [](unsigned char c) { return c < ' ' || c == '*' || c == '?' || c == '/'; });
}

// The name on the host. None ends like kUnsaved.
std::string ToHostName(const std::string& name) {
    std::string host;
    for (size_t i = 0; i < name.size(); i++) {
        const unsigned char c = static_cast<unsigned char>(name[i]);
        const bool isLast = i + 1 == name.size();
        if (c < ' ' || c > '~' || std::strchr("\"%*/:<>?\\|", c) || (c == '.' && (i == 0 || isLast)) ||
            (c == ' ' && isLast)) {
            char code[4];
            SDL_snprintf(code, sizeof(code), "%%%02X", c);
            host += code;
        } else {
            host += name[i];
        }
    }
    return host;
}

// The name on the card, or an empty one for a file that isn't on it.
std::string ToCardName(const std::string& host) {
    std::string name;
    for (size_t i = 0; i < host.size(); i++) {
        int c = static_cast<unsigned char>(host[i]);
        if (c == '%') {
            c = static_cast<int>(SDL_strtol(host.substr(i + 1, 2).c_str(), nullptr, 16));
            i += 2;
        }
        name += static_cast<char>(c);
    }
    return IsName(name) && ToHostName(name) == host ? name : "";
}

std::string ToHostPath(const Card& card, const Place& place) {
    std::string path = card.folder;
    for (const std::string& name : place) {
        path += "/" + ToHostName(name);
    }
    return path;
}

Details Look(const Card& card, const Place& place) {
    Details details;
    SDL_PathInfo info;
    if (!place.empty() && !IsName(place.back())) {
        return details;
    }
    if (SDL_GetPathInfo(ToHostPath(card, place).c_str(), &info)) {
        details.created = info.create_time;
        details.modified = info.modify_time;
        if (info.type == SDL_PATHTYPE_FILE) {
            details.kind = Details::kFile;
            details.size = static_cast<Sint64>(info.size);
        } else if (info.type == SDL_PATHTYPE_DIRECTORY) {
            details.kind = Details::kFolder;
        }
    }
    if (place.empty()) {
        details.kind = Details::kFolder; // even before it's made
    }
    return details;
}

SDL_EnumerationResult SDLCALL AddHostName(void* names, const char*, const char* name) {
    static_cast<std::vector<std::string>*>(names)->push_back(name);
    return SDL_ENUM_CONTINUE;
}

std::vector<std::string> ListHostNames(const std::string& path) {
    std::vector<std::string> names;
    SDL_PathInfo info;
    if (!SDL_EnumerateDirectory(path.c_str(), AddHostName, &names) && SDL_GetPathInfo(path.c_str(), &info) &&
        info.type == SDL_PATHTYPE_DIRECTORY) {
        Deny("read", path);
    }
    return names;
}

// Everything in a folder on a card, in order.
std::vector<std::string> ListNames(const Card& card, const Place& place) {
    std::vector<std::string> names;
    for (const std::string& host : ListHostNames(ToHostPath(card, place))) {
        const std::string name = ToCardName(host);
        if (!name.empty()) {
            names.push_back(name);
        }
    }
    std::sort(names.begin(), names.end());
    return names;
}

// How many KB a file of this size takes.
Sint64 CountFileSpace(Sint64 size) {
    return (size + 1023) / 1024;
}

// How many KB the entries of a folder with so many names take. Each folder has two more.
Sint64 CountEntrySpace(size_t names) {
    return static_cast<Sint64>(names + 2 + 1) / 2;
}

Sint64 CountUsedSpace(const Card& card, const Place& place) {
    const std::vector<std::string> names = ListNames(card, place);
    Sint64 used = CountEntrySpace(names.size());
    for (const std::string& name : names) {
        Place entry = place;
        entry.push_back(name);
        const Details details = Look(card, entry);
        used += details.kind == Details::kFolder ? CountUsedSpace(card, entry) : CountFileSpace(details.size);
    }
    return used;
}

int CountSpace(int card) {
    Sint64 used = CountUsedSpace(cards[card], {});
    for (const OpenFile& file : files) {
        SDL_PathInfo old = {};
        if (file.isOpen && file.isChanged && file.card == card) {
            SDL_GetPathInfo(file.path.c_str(), &old);
            used +=
                CountFileSpace(static_cast<Sint64>(file.data.size())) - CountFileSpace(static_cast<Sint64>(old.size));
        }
    }
    return static_cast<int>(std::max<Sint64>(kCardSize - used, 0));
}

// How many KB one more entry in a folder takes.
int CountNewEntrySpace(const Card& card, const Place& folder) {
    const size_t names = ListNames(card, folder).size();
    return static_cast<int>(CountEntrySpace(names + 1) - CountEntrySpace(names));
}

// Finds the place that a name stands for, whether something is there or not. The folder it's in has to be.
int FindPlace(int card, const char* name, Place* place) {
    if (const int error = CheckMemoryCard(card)) {
        return error;
    }
    *place = name[0] == '/' ? Place() : cards[card].current;
    const std::string path = name;
    for (size_t start = 0, end; start < path.size(); start = end + 1) {
        end = std::min(path.find('/', start), path.size());
        const std::string part = path.substr(start, end - start);
        if (part == "..") {
            if (!place->empty()) {
                place->pop_back();
            }
        } else if (!part.empty() && part != ".") {
            if (Look(cards[card], *place).kind != Details::kFolder) {
                return kMemoryCardNoEntry;
            }
            place->push_back(part);
        }
    }
    return path.empty() ? kMemoryCardNoEntry : 0;
}

int FindFolder(int card, const char* name, Place* place) {
    if (const int error = FindPlace(card, name, place)) {
        return error;
    }
    switch (Look(cards[card], *place).kind) {
    case Details::kFolder:
        return 0;
    case Details::kFile:
        return kMemoryCardNotEmpty;
    default:
        return kMemoryCardNoEntry;
    }
}

// Finds what to delete or rename. The console refuses to do that by the names "." and "..".
int FindNamed(int card, const char* name, Place* place) {
    if (const int error = FindPlace(card, name, place)) {
        return error;
    }
    const std::string path = name;
    const std::string last = path.substr(path.rfind('/') + 1);
    return last == "." || last == ".." ? kMemoryCardDenied : 0;
}

OpenFile* GetFile(int file) {
    return file >= 0 && file < kMaxOpenFiles && files[file].isOpen ? &files[file] : nullptr;
}

// Replaces a file on the host, or makes it. If this fails, what was there still is.
int SaveFile(const std::string& path, const std::vector<unsigned char>& data) {
    const std::string written = path + kUnsaved;
    SDL_IOStream* const stream = SDL_IOFromFile(written.c_str(), "wb");
    bool worked = stream && SDL_WriteIO(stream, data.data(), data.size()) == data.size() && SDL_FlushIO(stream);
    worked = stream && SDL_CloseIO(stream) && worked;
    if (worked && SDL_RenamePath(written.c_str(), path.c_str())) {
        return 0;
    }
    const int error = Deny("save", path);
    SDL_RemovePath(written.c_str());
    return error;
}

// Removes a file, or a folder with everything in it that's on the card. A link is removed itself, and not what it leads
// to. Of what isn't on the card, only files that a host adds itself and this library's own go too, so a folder with
// anything else in it stays.
bool RemoveFromHost(const std::string& path) {
    if (SDL_RemovePath(path.c_str())) {
        return true;
    }
    for (const std::string& name : ListHostNames(path)) {
        if (!ToCardName(name).empty()) {
            RemoveFromHost(path + "/" + name);
        } else if (name.starts_with('.') || name.ends_with(kUnsaved)) {
            SDL_RemovePath((path + "/" + name).c_str());
        }
    }
    return SDL_RemovePath(path.c_str());
}

int EmptyCard(int card, bool isUnformatted) {
    if (CheckMemoryCard(card) == kNoMemoryCard) {
        return kNoMemoryCard;
    }
    for (OpenFile& file : files) {
        if (file.isOpen && file.card == card) {
            file = {};
        }
    }
    cards[card].current.clear();
    cards[card].isUnformatted = isUnformatted;
    int result = 0;
    for (const std::string& name : ListNames(cards[card], {})) {
        const std::string path = ToHostPath(cards[card], {name});
        if (!RemoveFromHost(path)) {
            result = Deny("remove", path);
        }
    }
    return result;
}

// '?' is also allowed after the end of a name, and then ends the comparison.
bool Matches(const char* name, const char* pattern) {
    switch (*pattern) {
    case '\0':
        return *name == '\0';
    case '?':
        return *name == '\0' || Matches(name + 1, pattern + 1);
    case '*':
        pattern += std::strspn(pattern, "*?");
        if (*pattern == '\0') {
            return true;
        }
        while (*name != '\0' && !Matches(name, pattern)) {
            name++;
        }
        return *name != '\0';
    default:
        return *name == *pattern && Matches(name + 1, pattern + 1);
    }
}

MemoryCardTime ToConsoleTime(SDL_Time time) {
    SDL_DateTime date = {};
    SDL_TimeToDateTime(time + SDL_SECONDS_TO_NS(9 * 60 * 60), &date, false);
    return {0,
            static_cast<unsigned char>(date.second),
            static_cast<unsigned char>(date.minute),
            static_cast<unsigned char>(date.hour),
            static_cast<unsigned char>(date.day),
            static_cast<unsigned char>(date.month),
            static_cast<unsigned short>(date.year)};
}

MemoryCardEntry Describe(const Card& card, const Place& folder, const std::string& name) {
    Place place = folder;
    if (name == "..") {
        place.pop_back();
    } else if (name != ".") {
        place.push_back(name);
    }
    const Details details = Look(card, place);
    const bool isFolder = details.kind == Details::kFolder;
    MemoryCardEntry entry = {};
    entry.created = ToConsoleTime(details.created);
    entry.modified = ToConsoleTime(details.modified);
    entry.size = static_cast<unsigned int>(details.size);
    entry.attributes = isFolder ? kMemoryCardFolderAttributes : kMemoryCardFileAttributes;
    SDL_strlcpy(entry.name, name.c_str(), sizeof(entry.name));
    return entry;
}

} // namespace

void SetMemoryCardFolder(const char* folder) {
    for (OpenFile& file : files) {
        file = {};
    }
    for (int card = 0; card < kMemoryCards; card++) {
        cards[card] = {};
        cards[card].folder = std::string(folder) + "/" + std::to_string(card + 1);
    }
}

int CheckMemoryCard(int card) {
    if (card < 0 || card >= kMemoryCards || cards[card].folder.empty()) {
        return kNoMemoryCard;
    }
    if (cards[card].isUnformatted) {
        return kMemoryCardNotFormatted;
    }
    const bool isNew = !cards[card].wasUsed;
    cards[card].wasUsed = true;
    return isNew ? kMemoryCardChanged : 0;
}

int GetMemoryCardSpace(int card) {
    const int error = CheckMemoryCard(card);
    return error != 0 ? error : CountSpace(card);
}

int OpenMemoryCardFile(int card, const char* name, int mode) {
    Place place;
    if (const int error = FindPlace(card, name, &place)) {
        return error;
    }
    OpenFile* const end = files + kMaxOpenFiles;
    OpenFile* const opened = std::find_if(files, end, [](const OpenFile& file) { return !file.isOpen; });
    if (opened == end) {
        return kMemoryCardTooManyFiles;
    }
    const bool isCreated = (mode & kMemoryCardCreate) != 0;
    OpenFile file = {};
    file.isOpen = true;
    file.card = card;
    file.path = ToHostPath(cards[card], place);
    const Details details = Look(cards[card], place);
    if (details.kind != Details::kFolder) { // the console opens a folder too, but not to read or write
        file.isReadable = (mode & kMemoryCardRead) != 0;
        file.isWritable = (mode & kMemoryCardWrite) != 0 || isCreated;
    }
    if (details.kind == Details::kNothing) {
        if (!isCreated || !IsName(place.back())) {
            return kMemoryCardNoEntry;
        }
        place.pop_back();
        if (CountSpace(card) < CountNewEntrySpace(cards[card], place)) {
            return kMemoryCardFull;
        }
        if (!SDL_CreateDirectory(cards[card].folder.c_str())) {
            return Deny("make", cards[card].folder);
        }
        if (const int error = SaveFile(file.path, {})) {
            return error;
        }
    } else if (file.isWritable && std::any_of(files, end, [&](const OpenFile& other) {
                   return other.isOpen && other.isWritable && other.path == file.path;
               })) {
        return kMemoryCardDenied;
    } else if (details.kind == Details::kFile && isCreated) {
        file.isChanged = true;
    } else if (details.size > kCardSize * 1024) { // only the host could have made this
        return kMemoryCardDenied;
    } else if (details.kind == Details::kFile) {
        size_t size;
        void* const data = SDL_LoadFile(file.path.c_str(), &size);
        if (!data) {
            return Deny("read", file.path);
        }
        file.data.assign(static_cast<unsigned char*>(data), static_cast<unsigned char*>(data) + size);
        SDL_free(data);
    }
    *opened = std::move(file);
    return static_cast<int>(opened - files);
}

int CloseMemoryCardFile(int file) {
    OpenFile* const closed = GetFile(file);
    if (!closed) {
        return kMemoryCardNoEntry;
    }
    const int result = closed->isChanged ? SaveFile(closed->path, closed->data) : 0;
    *closed = {};
    return result;
}

int SeekMemoryCardFile(int file, int offset, int origin) {
    OpenFile* const moved = GetFile(file);
    if (!moved) {
        return kMemoryCardNoEntry;
    }
    const Sint64 start = origin == 0 ? 0 : origin == 2 ? static_cast<Sint64>(moved->data.size()) : moved->position;
    moved->position = static_cast<int>(std::clamp<Sint64>(start + offset, 0, INT_MAX));
    return moved->position;
}

int ReadMemoryCardFile(int file, void* data, int size) {
    OpenFile* const read = GetFile(file);
    if (!read) {
        return kMemoryCardNoEntry;
    }
    if (!read->isReadable) {
        return kMemoryCardDenied;
    }
    const int count = std::clamp(static_cast<int>(read->data.size()) - read->position, 0, std::max(size, 0));
    if (count > 0) {
        std::memcpy(data, &read->data[read->position], count);
        read->position += count;
    }
    return count;
}

int WriteMemoryCardFile(int file, const void* data, int size) {
    OpenFile* const written = GetFile(file);
    if (!written) {
        return kMemoryCardNoEntry;
    }
    if (!written->isWritable) {
        return kMemoryCardDenied;
    }
    if (size <= 0) {
        return 0;
    }
    const Sint64 oldSize = static_cast<Sint64>(written->data.size());
    const Sint64 newSize = std::max(oldSize, static_cast<Sint64>(written->position) + size);
    if (CountFileSpace(newSize) - CountFileSpace(oldSize) > CountSpace(written->card)) {
        *written = {};
        return kMemoryCardFull;
    }
    written->data.resize(static_cast<size_t>(newSize));
    std::memcpy(&written->data[written->position], data, size);
    written->position += size;
    written->isChanged = true;
    return size;
}

int MakeMemoryCardFolder(int card, const char* name) {
    Place place;
    if (const int error = FindPlace(card, name, &place)) {
        return error;
    }
    if (Look(cards[card], place).kind != Details::kNothing || !IsName(place.back())) {
        return kMemoryCardNoEntry;
    }
    if (place.size() > 1) {
        return kMemoryCardDenied;
    }
    if (CountSpace(card) < CountNewEntrySpace(cards[card], {}) + CountEntrySpace(0)) {
        return kMemoryCardFull;
    }
    const std::string path = ToHostPath(cards[card], place);
    return SDL_CreateDirectory(path.c_str()) ? 0 : Deny("make", path);
}

int ChangeMemoryCardFolder(int card, const char* name, char* path) {
    Place place;
    if (const int error = FindFolder(card, name, &place)) {
        return error;
    }
    cards[card].current = place;
    if (path) {
        std::string text = place.empty() ? "/" : "";
        for (const std::string& part : place) {
            text += "/" + part;
        }
        SDL_strlcpy(path, text.c_str(), kMemoryCardPathSize);
    }
    return 0;
}

int DeleteFromMemoryCard(int card, const char* name) {
    Place place;
    if (const int error = FindNamed(card, name, &place)) {
        return error;
    }
    const Details details = Look(cards[card], place);
    if (place.empty() || details.kind == Details::kNothing) {
        return kMemoryCardNoEntry;
    }
    if (details.kind == Details::kFolder && !ListNames(cards[card], place).empty()) {
        return kMemoryCardNotEmpty;
    }
    const std::string path = ToHostPath(cards[card], place);
    for (const OpenFile& file : files) {
        if (file.isOpen && file.path == path) {
            return kMemoryCardDenied;
        }
    }
    return RemoveFromHost(path) ? 0 : Deny("remove", path);
}

int RenameOnMemoryCard(int card, const char* name, const char* newName) {
    Place place;
    if (const int error = FindNamed(card, name, &place)) {
        return error;
    }
    if (place.empty()) {
        return kMemoryCardDenied;
    }
    const std::string path = ToHostPath(cards[card], place);
    const bool isThere = Look(cards[card], place).kind != Details::kNothing;
    place.back() = newName;
    if (!isThere || !IsName(newName) || Look(cards[card], place).kind != Details::kNothing) {
        return kMemoryCardNoEntry;
    }
    const std::string newPath = ToHostPath(cards[card], place);
    if (!SDL_RenamePath(path.c_str(), newPath.c_str())) {
        return Deny("rename", path);
    }
    // An open file stays open, and so does one in a folder.
    for (OpenFile& file : files) {
        if (file.isOpen && (file.path == path || file.path.starts_with(path + "/"))) {
            file.path.replace(0, path.size(), newPath);
        }
    }
    return 0;
}

int ListMemoryCard(int card, const char* pattern, int first, MemoryCardEntry* entries, int count) {
    const std::string text = pattern;
    const size_t slash = text.rfind('/');
    const size_t start = slash == std::string::npos ? 0 : slash + 1;
    Place folder;
    if (const int error = FindFolder(card, start == 0 ? "." : text.substr(0, start).c_str(), &folder)) {
        return error;
    }
    std::vector<std::string> names = ListNames(cards[card], folder);
    if (!folder.empty()) {
        names.insert(names.begin(), {".", ".."});
    }
    int found = 0;
    for (const std::string& name : names) {
        if (!Matches(name.c_str(), pattern + start) || first-- > 0) {
            continue;
        }
        if (count >= 0) {
            if (found == count) {
                break;
            }
            entries[found] = Describe(cards[card], folder, name);
        }
        found++;
    }
    return found;
}

int CountFreeMemoryCardEntries(int card, const char* folder) {
    Place place;
    if (const int error = FindFolder(card, folder, &place)) {
        return error;
    }
    return 1 - CountNewEntrySpace(cards[card], place);
}

int FormatMemoryCard(int card) {
    return EmptyCard(card, false);
}

int UnformatMemoryCard(int card) {
    return EmptyCard(card, true);
}

} // namespace Ps2Host
