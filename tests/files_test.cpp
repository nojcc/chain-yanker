// Checks the archive reader, the file list and the file functions in the bindings, on
// small made-up archives.
#include <filesystem>
#include <string>
#include <vector>

#include <SDL3/SDL.h>
#include <SDL3/SDL_main.h>

#include "bindings/cri.h"
#include "copy/afs.h"
#include "copy/copy.h"
#include "copy/file_list.h"
#include "copy/files.h"
#include "copy/program.h"
#include "made_up_game.h"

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

static bool ListIsValid(const Bytes& data) {
    std::vector<Files::NamedFile> files;
    std::string error;
    const bool valid = Files::ParseFileList(data, &files, &error);
    CHECK(valid || (files.empty() && !error.empty()));
    return valid;
}

static void TestFileList() {
    // Names: 0 "a", 2 "b.x", 6 "..", 9 "c/d", 13 "e" without an end.
    const std::string names("a\0b.x\0..\0c/d\0e", 14);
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
    for (const uint32_t name : {6u, 9u, 13u, 14u}) {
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

static void TestGameFunctions() {
    const Bytes large = Pattern(5000, 1);
    const Bytes small = Pattern(100, 9);
    const Bytes inner = MakeAfs({small, large});
    const Bytes list = MakeList(std::string("x.bin\0", 6), {{2, 0, 0}, {3, 0, 0}});
    Save("_data.afs", MakeAfs({large, {}, inner, small}));
    Save("GODHAND.FST", list);
    Save("SLUS_215.03", MakeProgram({{0x1000, Pattern(20, 3)}, {0x1014, Pattern(20, 5)}}));

    // Nothing works before the game is open.
    CHECK(func_00323618("GodHand.fst", nullptr) == nullptr);
    CHECK(func_00323918(0, 0) == nullptr);
    CHECK(func_00322AF8(0, "_DATA.AFS", nullptr, nullptr) == -1);
    CHECK(func_00323000(0) == 4);
    CHECK(Copy_GetProgramData(0x1000, 1) == nullptr);

    std::string error;
    CHECK(Copy::OpenGame(sFolder.string(), &error));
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

    // Files in the folder.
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
    handle = func_00323918(0, 0);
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

    CHECK(func_00323918(0, 4) == nullptr);
    CHECK(func_00323918(0, -1) == nullptr);
    CHECK(func_00323918(-1, 0) == nullptr);
    CHECK(func_00323918(5, 0) == nullptr);
    handle = func_00323918(0, 1);
    CHECK(func_003243C8(handle) == 0);
    CHECK(func_00323E80(handle, 1, buffer.data()) == 0);
    ADXF_Close(handle);

    // An archive inside the archive.
    CHECK(func_00322A68(5, 0, 0, nullptr) == -1);
    CHECK(func_00323000(5) == 4);
    CHECK(func_00322A68(5, 0, 2, nullptr) == 0);
    CHECK(func_00323000(5) == 3);
    handle = func_00323918(5, 0);
    CHECK(func_003243C8(handle) == 1);
    CHECK(func_00323E80(handle, 1, buffer.data()) == 1);
    CHECK(Same(buffer.data(), small, 0, 2048));
    ADXF_Close(handle);

    // There are 16 handles, and closing one frees it.
    void* handles[16];
    for (void*& each : handles) {
        each = func_00323918(0, 3);
        CHECK(each != nullptr);
    }
    CHECK(func_00323918(0, 3) == nullptr);
    ADXF_Close(handles[7]);
    CHECK(func_00323918(0, 3) == handles[7]);
    for (void* each : handles) {
        ADXF_Close(each);
    }
}

static std::string OpenError() {
    std::string error;
    CHECK(!Copy::OpenGame(sFolder.string(), &error));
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
}

int main(int, char**) {
    MakeFolder();
    TestAfs();
    TestFileList();
    TestGameFunctions();
    TestDamagedGame();
    Copy::CloseGame();
    return Finish();
}
