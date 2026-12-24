#include "copy/program.h"

#include <cstring>

namespace Files {

static constexpr size_t kHeaderSize = 52;
static constexpr size_t kSegmentSize = 32;
static constexpr uint64_t kMaxSize = 1 << 26;
static constexpr uint32_t kLoad = 1;

// 32-bit and little-endian, then an executable for MIPS.
static constexpr unsigned char kMagic[] = {0x7F, 'E', 'L', 'F', 1, 1};
static constexpr unsigned char kKind[] = {2, 0, 8, 0};

const unsigned char* Program::Find(uint32_t address, uint32_t size) const {
    for (const Segment& segment : segments) {
        if (address >= segment.address && address - segment.address < segment.size &&
            size <= segment.size - (address - segment.address)) {
            return &data[segment.offset + (address - segment.address)];
        }
    }
    return nullptr;
}

bool ReadProgram(const File& file, Program* program, std::string* error) {
    std::vector<unsigned char>& data = program->data;
    program->segments.clear();
    if (file.Size() < kHeaderSize || file.Size() > kMaxSize) {
        *error = "it isn't a PS2 program";
        return false;
    }
    data.resize(static_cast<size_t>(file.Size()));
    if (!file.Read(0, data.data(), data.size())) {
        *error = "it can't be read";
        return false;
    }
    if (std::memcmp(&data[0], kMagic, sizeof(kMagic)) != 0 || std::memcmp(&data[16], kKind, sizeof(kKind)) != 0) {
        *error = "it isn't a PS2 program";
        return false;
    }
    const uint32_t table = ReadLe32(&data[28]);
    const uint32_t count = data[44] | static_cast<uint32_t>(data[45]) << 8;
    for (uint32_t i = 0; i < count; i++) {
        const uint64_t entry = table + static_cast<uint64_t>(i) * kSegmentSize;
        if (entry + kSegmentSize > data.size()) {
            *error = "it's incomplete";
            return false;
        }
        const unsigned char* header = &data[static_cast<size_t>(entry)];
        const Program::Segment segment = {ReadLe32(&header[8]), ReadLe32(&header[4]), ReadLe32(&header[16])};
        if (ReadLe32(header) != kLoad || segment.size == 0) {
            continue;
        }
        if (static_cast<uint64_t>(segment.offset) + segment.size > data.size()) {
            *error = "it's incomplete";
            return false;
        }
        program->segments.push_back(segment);
    }
    return true;
}

} // namespace Files
