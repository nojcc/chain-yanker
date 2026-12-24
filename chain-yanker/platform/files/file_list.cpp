#include "files/file_list.h"

#include <cstring>
#include <set>

namespace Files {

static constexpr size_t kHeaderSize = 16;
static constexpr size_t kEntrySize = 12;
static constexpr uint32_t kVersion = 0x3F800000; // 1.0f
static constexpr int kMaxDepth = 16;

namespace {

class Parser {
  public:
    Parser(const std::vector<unsigned char>& data, std::vector<NamedFile>* files) : mData(data), mFiles(files) {
    }

    bool Parse() {
        if (mData.size() < kHeaderSize || std::memcmp(mData.data(), "FST", 4) != 0 || ReadLe32(&mData[4]) != kVersion) {
            return false;
        }
        mNames = ReadLe32(&mData[8]);
        mEntries = ReadLe32(&mData[12]);
        return mNames >= kHeaderSize && mNames <= mEntries && mEntries <= mData.size() && ParseFolder(0, "", 0);
    }

  private:
    // Names become file names, so one that could lead out of its folder is refused.
    bool GetName(uint32_t offset, std::string* name) const {
        if (offset >= mEntries - mNames) {
            return false;
        }
        const char* start = reinterpret_cast<const char*>(&mData[mNames + offset]);
        const void* end = std::memchr(start, 0, mEntries - mNames - offset);
        if (!end) {
            return false;
        }
        name->assign(start, static_cast<const char*>(end));
        if (name->empty() || *name == "." || *name == "..") {
            return false;
        }
        for (const char c : *name) {
            if (c < ' ' || c > '~' || std::strchr("/\\:*?\"<>|", c)) {
                return false;
            }
        }
        return true;
    }

    bool ParseFolder(size_t offset, const std::string& prefix, int depth) {
        if (depth > kMaxDepth || !mSeen.insert(offset).second) {
            return false;
        }
        const size_t size = mData.size() - mEntries;
        for (; offset <= size && size - offset >= kEntrySize; offset += kEntrySize) {
            const unsigned char* entry = &mData[mEntries + offset];
            if (entry[0] == 3) {
                return true;
            }
            std::string name;
            if (!GetName(ReadLe32(&entry[4]), &name)) {
                return false;
            }
            const uint32_t value = ReadLe32(&entry[8]);
            if (entry[0] == 2) {
                mFiles->push_back({prefix + name, value});
            } else if (entry[0] != 1 || !ParseFolder(value, prefix + name + "/", depth + 1)) {
                return false;
            }
        }
        return false;
    }

    const std::vector<unsigned char>& mData;
    std::vector<NamedFile>* mFiles;
    std::set<size_t> mSeen;
    size_t mNames = 0;
    size_t mEntries = 0;
};

} // namespace

bool ParseFileList(const std::vector<unsigned char>& data, std::vector<NamedFile>* files, std::string* error) {
    files->clear();
    if (!Parser(data, files).Parse()) {
        files->clear();
        *error = "it isn't a valid file list";
        return false;
    }
    return true;
}

} // namespace Files
