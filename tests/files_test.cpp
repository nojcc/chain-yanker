// Checks the readers of archives and disc images, the file list and the file functions in
// the bindings, on small made-up ones. With the argument "image", the game that the
// functions read is in a disc image.
#include <cstring>
#include <filesystem>
#include <string>
#include <vector>

#include <SDL3/SDL.h>
#include <SDL3/SDL_main.h>

#include "bindings/cri.h"
#include "copy/afs.h"
#include "copy/copy.h"
#include "copy/disc.h"
#include "copy/file_list.h"
#include "copy/files.h"
#include "copy/program.h"
#include "made_up_game.h"
#include "ps2/translated.h"

// The library's own header declares the function as returning an int, which holds the handle's address.
static void* OpenByNumber(int partition, int index) {
    const int handle = func_00323918(partition, index);
    return handle != 0 ? PTR(void*, handle) : nullptr;
}

static std::string AfsError(const Bytes& data) {
    std::string error;
    std::vector<Files::Range> files;
    const auto file = Files::File::Open(Save("test.bin", data), &error);
    CHECK(file != nullptr);
    if (file && Files::ReadAfs(*file, {0, file->Size()}, &files, &error)) {
        return "";
    }
    CHECK(files.empty());
    return error;
}

static void TestAfs() {
    const Bytes good = MakeAfs({Pattern(5000, 1), {}, Pattern(3, 2)});
    std::string error;
    std::vector<Files::Range> files;
    const auto file = Files::File::Open(Save("good.bin", good), &error);
    CHECK(file && Files::ReadAfs(*file, {0, file->Size()}, &files, &error));
    CHECK(files.size() == 3);
    CHECK(files[0].offset == 2048 && files[0].size == 5000);
    CHECK(files[1].size == 0);
    CHECK(files[2].offset == 2048 + 3 * 2048 && files[2].size == 3);

    CHECK(AfsError(MakeAfs({})) == "");
    CHECK(AfsError({}) == "it isn't an AFS archive");
    CHECK(AfsError(Pattern(4096, 0)) == "it isn't an AFS archive");
    CHECK(AfsError(Bytes(good.begin(), good.begin() + 20)) == "it ends in the middle of its file table");
    CHECK(AfsError(Bytes(good.begin(), good.begin() + 4096)) == "it's incomplete: file 0 ends after the archive does");
    Bytes bad = good;
    Put32(&bad, 4, 0x10001);
    CHECK(AfsError(bad).find("65537 files") != std::string::npos);
    bad = good;
    Put32(&bad, 8, 8);
    CHECK(AfsError(bad) == "file 0 overlaps its file table");
    bad = good;
    Put32(&bad, 12, 0xFFFFFFFF);
    CHECK(AfsError(bad).find("incomplete") != std::string::npos);

    CHECK(Files::File::Open((sFolder / "none").string(), &error) == nullptr);
    CHECK(error.find("none") != std::string::npos);
}

struct DiscEntry {
    std::string name;
    Bytes data;
    unsigned char flags = 0;
};

static constexpr size_t kSector = 2048;
static constexpr size_t kList = 19 * kSector; // where the list of files is in the images that MakeDisc makes

// Numbers on a disc are there twice, and the second time the other way around.
static void PutBoth(Bytes* data, size_t offset, size_t value) {
    Put32(data, offset, static_cast<uint32_t>(value));
    std::reverse_copy(&(*data)[offset], &(*data)[offset + 4], &(*data)[offset + 4]);
}

// An image of a disc with these entries in its outermost folder.
static Bytes MakeDisc(std::vector<DiscEntry> entries) {
    // Every folder starts with itself and the one that it's in.
    entries.insert(entries.begin(), {{std::string(1, '\0'), {}, 2}, {std::string(1, '\1'), {}, 2}});
    std::vector<size_t> places;
    size_t end = kList;
    for (const DiscEntry& entry : entries) {
        const size_t length = (33 + entry.name.size() + 1) / 2 * 2;
        if (end % kSector + length > kSector) { // it would go on in the next sector
            end = (end / kSector + 1) * kSector;
        }
        places.push_back(end);
        end += length;
    }
    Bytes image((end + kSector - 1) / kSector * kSector);
    const size_t listSize = image.size() - kList;
    for (size_t i = 0; i < entries.size(); i++) {
        const size_t place = places[i];
        const bool isFolder = entries[i].flags == 2;
        image[place] = static_cast<unsigned char>((33 + entries[i].name.size() + 1) / 2 * 2);
        PutBoth(&image, place + 2, isFolder ? kList / kSector : image.size() / kSector);
        PutBoth(&image, place + 10, isFolder ? listSize : entries[i].data.size());
        image[place + 25] = entries[i].flags;
        image[place + 32] = static_cast<unsigned char>(entries[i].name.size());
        std::memcpy(&image[place + 33], entries[i].name.data(), entries[i].name.size());
        image.insert(image.end(), entries[i].data.begin(), entries[i].data.end());
        image.resize((image.size() + kSector - 1) / kSector * kSector, 0xEE);
    }
    // What describes the disc: one that isn't about files, the one with the folder, and the end.
    const unsigned char kinds[] = {0, 1, 255};
    for (size_t i = 0; i < 3; i++) {
        image[(16 + i) * kSector] = kinds[i];
        std::memcpy(&image[(16 + i) * kSector + 1], "CD001", 5);
    }
    std::memcpy(&image[17 * kSector + 156], &image[kList], 34);
    return image;
}

static std::string DiscError(const Bytes& data) {
    std::string error;
    std::vector<Files::DiscFile> files;
    const auto file = Files::File::Open(Save("test.iso", data), &error);
    CHECK(file != nullptr);
    if (file && Files::ReadDisc(*file, &files, &error)) {
        return "";
    }
    CHECK(files.empty());
    return error;
}

static void TestDisc() {
    // Enough files for a list of several sectors.
    std::vector<DiscEntry> entries = {{"FIRST.BIN;1", Pattern(3000, 1)},     {"FOLDER", {}, 2},
                                      {"PIECES.BIN;1", Pattern(9, 1), 0x80}, {"HIDDEN.BIN;1", Pattern(9, 1), 1},
                                      {"SHORT.;12", Pattern(1, 2)},          {"PLAIN", {}}};
    for (int i = 0; i < 120; i++) {
        entries.push_back({"FILE" + std::to_string(i) + ".DAT;1", Pattern(static_cast<size_t>(i) * 20, 3)});
    }
    const Bytes image = MakeDisc(entries);
    const std::string path = Save("disc.iso", image);
    std::string error;
    std::vector<Files::DiscFile> files;
    auto file = Files::File::Open(path, &error);
    CHECK(file && Files::ReadDisc(*file, &files, &error));
    CHECK(files.size() == 124);
    CHECK(files[0].name == "FIRST.BIN" && files[1].name == "HIDDEN.BIN");
    CHECK(files[2].name == "SHORT" && files[3].name == "PLAIN");
    for (size_t i = 0; i < files.size(); i++) {
        const DiscEntry& entry = entries[i < 1 ? i : i + 2];
        CHECK(entry.name.starts_with(files[i].name) && files[i].range.size == entry.data.size());
        file = Files::File::OpenPart(path, files[i].range, &error);
        Bytes data(entry.data.size());
        CHECK(file && file->Size() == data.size() && file->Read(0, data.data(), data.size()) && data == entry.data);
    }

    // A part of a file has only its own bytes.
    file = Files::File::OpenPart(path, files[0].range, &error);
    unsigned char byte;
    CHECK(file && file->Read(2999, &byte, 1) && byte == entries[0].data[2999]);
    CHECK(!file->Read(3000, &byte, 1));
    CHECK(Files::File::OpenPart(path, {image.size(), 0}, &error) != nullptr);
    CHECK(Files::File::OpenPart(path, {image.size() - 1, 2}, &error) == nullptr);
    CHECK(error.ends_with("disc.iso is incomplete."));
    CHECK(Files::File::OpenPart(path, {image.size() + 1, 0}, &error) == nullptr);

    CHECK(DiscError(MakeDisc({})) == "");
    const std::string other = "it isn't a disc image that the port can read, which is usually an .iso file";
    CHECK(DiscError({}) == other && DiscError(Pattern(100000, 1)) == other);
    CHECK(DiscError(Bytes(image.begin(), image.begin() + 17 * kSector)) == other);
    CHECK(DiscError(Bytes(image.begin(), image.begin() + 18 * kSector)) == "it's incomplete");
    CHECK(DiscError(Bytes(image.begin(), image.begin() + kList + kSector)) == "it's incomplete");
    Bytes bad = image;
    bad[17 * kSector] = 2; // none has the folder
    CHECK(DiscError(bad) == other);
    const std::string damaged = "its list of files is damaged";
    bad = image;
    PutBoth(&bad, 17 * kSector + 156 + 10, 0x7FFFFFFF);
    CHECK(DiscError(bad) == damaged);
    bad = image;
    bad[kList] = 33; // no room for a name
    CHECK(DiscError(bad) == damaged);
    bad = image;
    bad[kList + 32] = 2; // a name that's longer than the entry
    CHECK(DiscError(bad) == damaged);
    bad = image;
    bad[kList + 34] = 255; // entries that end after the sector
    for (size_t place = kList + 34 + 255; place < kList + kSector; place += 255) {
        bad[place] = 255;
        bad[place + 32] = 1;
    }
    CHECK(DiscError(bad) == damaged);
}

static bool ListIsValid(const Bytes& data) {
    std::vector<Files::NamedFile> files;
    std::string error;
    const bool valid = Files::ParseFileList(data, &files, &error);
    CHECK(valid || (files.empty() && !error.empty()));
    return valid;
}

static void TestFileList() {
    // Names: 0 "a", 2 "b.x", 6 "..", 9 "c/d", 13 "eee" without an end.
    const std::string names("a\0b.x\0..\0c/d\0eee", 16);
    const Bytes good = MakeList(names, {{1, 0, 36}, {2, 2, 7}, {3, 0, 0}, {2, 2, 5}, {3, 0, 0}});
    std::vector<Files::NamedFile> files;
    std::string error;
    CHECK(Files::ParseFileList(good, &files, &error));
    CHECK(files.size() == 2);
    CHECK(files[0].path == "a/b.x" && files[0].index == 5);
    CHECK(files[1].path == "b.x" && files[1].index == 7);

    CHECK(ListIsValid(MakeList(names, {{3, 0, 0}})));
    CHECK(!ListIsValid({}));
    CHECK(!ListIsValid(Bytes(good.begin(), good.end() - 1)));              // no end
    CHECK(!ListIsValid(MakeList(names, {{1, 0, 0}, {3, 0, 0}})));          // a folder inside itself
    CHECK(!ListIsValid(MakeList(names, {{1, 0, 0xFFFFFFFC}, {3, 0, 0}}))); // a folder out of range
    CHECK(!ListIsValid(MakeList(names, {{4, 0, 0}, {3, 0, 0}})));          // an unknown type
    for (const uint32_t name : {6u, 9u, 13u, 16u}) {
        CHECK(!ListIsValid(MakeList(names, {{2, name, 0}, {3, 0, 0}})));
    }
    Bytes bad = good;
    Put32(&bad, 12, 0xFFFF);
    CHECK(!ListIsValid(bad));
}

static bool Same(const unsigned char* data, const Bytes& file, size_t offset, size_t size) {
    for (size_t i = 0; i < size; i++) {
        if (data[i] != (offset + i < file.size() ? file[offset + i] : 0)) {
            return false;
        }
    }
    return true;
}

static void TestGameFunctions(bool isImage) {
    const Bytes large = Pattern(5000, 1);
    const Bytes small = Pattern(100, 9);
    const Bytes inner = MakeAfs({small, large});
    const Bytes list = MakeList(std::string("x.bin\0", 6), {{2, 0, 0}, {3, 0, 0}});
    const Bytes archive = MakeAfs({large, {}, inner, small});
    const Bytes program = MakeProgram({{0x1000, Pattern(20, 3)}, {0x1014, Pattern(20, 5)}});
    std::string game = sFolder.string();
    if (isImage) {
        game =
            Save("game.iso", MakeDisc({{"SLUS_215.03;1", program}, {"_DATA.AFS;1", archive}, {"GODHAND.FST;1", list}}));
    } else {
        Save("_data.afs", archive);
        Save("GODHAND.FST", list);
        Save("SLUS_215.03", program);
    }

    // Nothing works before the game is open.
    CHECK(func_00323618("GodHand.fst", nullptr) == nullptr);
    CHECK(OpenByNumber(0, 0) == nullptr);
    CHECK(func_00322AF8(0, "_DATA.AFS", nullptr, nullptr) == -1);
    CHECK(func_00323000(0) == 4);
    CHECK(Copy_GetProgramData(0x1000, 1) == nullptr);

    std::string error;
    CHECK(Copy::OpenGame(game, &error));
    CHECK(error.empty());

    const void* data = Copy_GetProgramData(0x1004, 16);
    CHECK(data != nullptr && std::memcmp(data, &Pattern(20, 3)[4], 16) == 0);
    data = Copy_GetProgramData(0x1014, 20);
    CHECK(data != nullptr && std::memcmp(data, Pattern(20, 5).data(), 20) == 0);
    for (const uint32_t address : {0xFFFu, 0x1005u, 0x1019u, 0x1028u, 0xFFFFFFFFu}) {
        CHECK(Copy_GetProgramData(address, 16) == nullptr);
    }
    CHECK(Copy_GetProgramData(0x1004, 0xFFFFFFFF) == nullptr);

    // The game loads the archive as partition 0, then waits for status 3.
    CHECK(func_00322AF8(0, "GodHand.fst", nullptr, nullptr) == -1);
    CHECK(func_00322AF8(256, "_DATA.AFS", nullptr, nullptr) == -3);
    CHECK(func_00322AF8(0, "_DATA.AFS", nullptr, nullptr) == 0);
    CHECK(func_00323000(0) == 3);
    CHECK(func_00323000(1) == -3);

    // Files next to the archive.
    Bytes buffer(5 * 2048, 0xAA);
    void* handle = func_00323618("GodHand.fst", nullptr);
    CHECK(handle != nullptr);
    CHECK(func_003243C8(handle) == 1);
    CHECK(func_00323E80(handle, 1, buffer.data()) == 1);
    CHECK(Same(buffer.data(), list, 0, 2048));
    ADXF_Close(handle);
    CHECK(func_00323618("missing", nullptr) == nullptr);
    CHECK(func_00323618(nullptr, nullptr) == nullptr);

    // A file in the archive, read in parts.
    handle = OpenByNumber(0, 0);
    CHECK(handle != nullptr);
    CHECK(func_003243C8(handle) == 3);
    CHECK(func_003244C8(handle) == 1);
    buffer.assign(buffer.size(), 0xAA);
    CHECK(func_00323E80(handle, 1, buffer.data()) == 1);
    CHECK(func_003244C8(handle) == 3);
    CHECK(Same(buffer.data(), large, 0, 2048));
    CHECK(buffer[2048] == 0xAA);
    // Asking for more than is left reads the rest, and zeros up to the sector's end.
    CHECK(func_00323E80(handle, 5, buffer.data()) == 2);
    CHECK(Same(buffer.data(), large, 2048, 4096));
    CHECK(buffer[4096] == 0xAA);
    CHECK(func_00323E80(handle, 1, buffer.data()) == 0);
    CHECK(func_003244C8(handle) == 3);

    CHECK(func_00324258(handle, 2, 0) == 2);
    CHECK(func_00324258(handle, -1, 1) == 1);
    CHECK(func_00323E80(handle, 1, buffer.data()) == 1);
    CHECK(Same(buffer.data(), large, 2048, 2048));
    CHECK(func_00324258(handle, -3, 2) == 0);
    CHECK(func_00324258(handle, 0x7FFFFFFF, 1) == 3);
    CHECK(func_00324258(handle, -9, 0) == 0);
    CHECK(func_00324258(handle, 0, 3) == -3);
    CHECK(func_00324258(nullptr, 0, 0) == -3);
    CHECK(func_00323E80(handle, -1, buffer.data()) == -3);
    CHECK(func_00323E80(handle, 1, nullptr) == -3);
    CHECK(func_00323E80(nullptr, 1, buffer.data()) == -3);
    func_00324008(handle);
    CHECK(func_003244C8(handle) == 1);
    ADXF_Close(handle);
    ADXF_Close(nullptr);

    CHECK(OpenByNumber(0, 4) == nullptr);
    CHECK(OpenByNumber(0, -1) == nullptr);
    CHECK(OpenByNumber(-1, 0) == nullptr);
    CHECK(OpenByNumber(5, 0) == nullptr);
    handle = OpenByNumber(0, 1);
    CHECK(func_003243C8(handle) == 0);
    CHECK(func_00323E80(handle, 1, buffer.data()) == 0);
    ADXF_Close(handle);

    // An archive inside the archive.
    CHECK(func_00322A68(5, 0, 0, nullptr) == -1);
    CHECK(func_00323000(5) == 4);
    CHECK(func_00322A68(5, 0, 2, nullptr) == 0);
    CHECK(func_00323000(5) == 3);
    handle = OpenByNumber(5, 0);
    CHECK(func_003243C8(handle) == 1);
    CHECK(func_00323E80(handle, 1, buffer.data()) == 1);
    CHECK(Same(buffer.data(), small, 0, 2048));
    ADXF_Close(handle);

    // There are 16 handles, and closing one frees it.
    void* handles[16];
    for (void*& each : handles) {
        each = OpenByNumber(0, 3);
        CHECK(each != nullptr);
    }
    CHECK(OpenByNumber(0, 3) == nullptr);
    ADXF_Close(handles[7]);
    CHECK(OpenByNumber(0, 3) == handles[7]);
    for (void* each : handles) {
        ADXF_Close(each);
    }
}

static std::string OpenError(const std::string& game = sFolder.string()) {
    std::string error;
    CHECK(!Copy::OpenGame(game, &error));
    return error;
}

static bool ProgramIsValid(const Bytes& data) {
    std::string error;
    Files::Program program;
    const auto file = Files::File::Open(Save("test.bin", data), &error);
    CHECK(file != nullptr);
    const bool valid = file && Files::ReadProgram(*file, &program, &error);
    CHECK(valid || !error.empty());
    return valid;
}

static void TestDamagedProgram() {
    const Bytes good = MakeProgram({{0x1000, Pattern(20, 3)}});
    CHECK(ProgramIsValid(good));
    CHECK(!ProgramIsValid({}));
    CHECK(!ProgramIsValid(Pattern(500, 1)));
    CHECK(!ProgramIsValid(Bytes(good.begin(), good.end() - 1)));    // a segment without its end
    CHECK(!ProgramIsValid(Bytes(good.begin(), good.begin() + 60))); // no program headers
    Bytes bad = good;
    bad[18] = 62; // for another processor
    CHECK(!ProgramIsValid(bad));
    bad = good;
    Put32(&bad, 28, 0xFFFFFFF0);
    CHECK(!ProgramIsValid(bad));
    bad = good;
    Put32(&bad, 52 + 4, 0xFFFFFFF0);
    CHECK(!ProgramIsValid(bad));
}

static void TestDamagedGame() {
    const Bytes list = MakeList(std::string("x\0", 2), {{2, 0, 1}, {3, 0, 0}});
    Save("_data.afs", MakeAfs({Pattern(9, 1)}));
    Save("GODHAND.FST", list);
    Save("SLUS_215.03", MakeProgram({}));
    CHECK(OpenError().find("files that _DATA.AFS doesn't have") != std::string::npos);
    Save("GODHAND.FST", Pattern(50, 1));
    CHECK(OpenError().find("GODHAND.FST can't be used") != std::string::npos);
    Save("_data.afs", Pattern(50, 1));
    CHECK(OpenError().find("_DATA.AFS can't be used") != std::string::npos);
    TestDamagedProgram();
    std::filesystem::remove(sFolder / "GODHAND.FST");
    CHECK(OpenError().find("doesn't contain GODHAND.FST.") != std::string::npos);
    std::filesystem::remove(sFolder / "_data.afs");
    std::filesystem::remove(sFolder / "SLUS_215.03");
    CHECK(OpenError().find("doesn't contain _DATA.AFS, GODHAND.FST, SLUS_215.03.") != std::string::npos);

    Bytes image = MakeDisc({{"_DATA.AFS;1", MakeAfs({Pattern(9, 1)})}, {"SLUS_215.03;1", MakeProgram({})}});
    CHECK(OpenError(Save("game.iso", image)).ends_with("game.iso doesn't contain GODHAND.FST."));
    image.resize(image.size() - 2 * kSector);
    CHECK(OpenError(Save("game.iso", image)).ends_with("game.iso is incomplete."));
    CHECK(OpenError(Save("game.iso", Pattern(9, 1))).find("game.iso can't be used: it isn't a disc") !=
          std::string::npos);
    CHECK(OpenError((sFolder / "none.iso").string()).find("There is no file or folder") == 0);
}

int main(int argc, char**) {
    MakeFolder();
    TestAfs();
    TestDisc();
    TestFileList();
    TestGameFunctions(argc > 1);
    TestDamagedGame();
    Copy::CloseGame();
    return Finish();
}
