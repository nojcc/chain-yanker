// Checks the PS2 memory card functions on made-up saves, in a folder of the test's own.
#include <cstdio>
#include <filesystem>
#include <string>
#include <vector>

#include <SDL3/SDL.h>
#include <SDL3/SDL_main.h>

#include "bindings/memcard.h"
#include "ps2host/memory_card.h"

static int sFailures;

#define CHECK(condition)                                                                                               \
    do {                                                                                                               \
        if (!(condition)) {                                                                                            \
            std::fprintf(stderr, "%s:%d: failed: %s\n", __FILE__, __LINE__, #condition);                               \
            sFailures++;                                                                                               \
        }                                                                                                              \
    } while (0)

// Fetches the result of a request, which has to have been taken and to have this number.
static int Fetch(int taken, int number) {
    int command = 0, result = 0;
    CHECK(taken == 0);
    CHECK(sceMcSync(0, &command, &result) == 1);
    CHECK(command == number);
    return result;
}

static void TestRefusals() {
    int value;
    char text[4];
    Ps2Host::MemoryCardEntry entry;
    const auto requests = [&](const char* name) {
        return std::vector<int>{sceMcOpen(0, 0, name, 1),      sceMcMkdir(0, 0, name),
                                sceMcChdir(0, 0, name, text),  sceMcGetDir(0, 0, name, 0, 1, &entry),
                                sceMcDelete(0, 0, name),       sceMcRename(0, 0, name, "new"),
                                sceMcRename(0, 0, "/a", name), sceMcGetEntSpace(0, 0, name)};
    };
    const auto others = [&] {
        return std::vector<int>{sceMcGetInfo(0, 0, &value, &value, &value),
                                sceMcClose(0),
                                sceMcSeek(0, 0, 0),
                                sceMcRead(0, text, 1),
                                sceMcWriteFast(0, text, 1),
                                sceMcFormat(0, 0),
                                sceMcUnformat(0, 0)};
    };
    CHECK(requests("/a") == std::vector<int>(8, -100) && requests(nullptr) == std::vector<int>(8, -100));
    CHECK(others() == std::vector<int>(7, -100));
    CHECK(sceMcSync(0, nullptr, nullptr) == -1);

    CHECK(sceMcInit() == 0 && sceMcSync(1, nullptr, nullptr) == -1);
    // A missing name isn't a request, so nothing waits for sceMcSync.
    CHECK(requests(nullptr) == std::vector<int>(8, -210) && sceMcSync(1, nullptr, nullptr) == -1);
    for (int result :
         {sceMcOpen(0, 0, "", 1), sceMcMkdir(0, 0, ""), sceMcDelete(0, 0, ""), sceMcRename(0, 0, "", "a")}) {
        CHECK(result == -210);
    }

    // Until a result is fetched, nothing else is taken.
    CHECK(sceMcClose(1) == 0);
    CHECK(requests("/a") == std::vector<int>(8, -200) && requests(nullptr) == std::vector<int>(8, -200));
    CHECK(others() == std::vector<int>(7, -200));
    int command = 0, result = 0;
    CHECK(sceMcSync(1, &command, &result) == 1 && command == 3 && result == -4);
    CHECK(sceMcSync(1, &command, &result) == -1);
    CHECK(sceMcClose(1) == 0 && sceMcSync(0, nullptr, nullptr) == 1);

    // Ending it forgets the request.
    CHECK(sceMcClose(1) == 0 && sceMcEnd() == 1 && sceMcSync(0, nullptr, nullptr) == -1);
    CHECK(sceMcClose(1) == -100 && sceMcInit() == 0 && Fetch(sceMcClose(1), 3) == -4);
}

static void TestInfo() {
    int type = -1, free = -1, format = -1;
    CHECK(Fetch(sceMcGetInfo(0, 0, &type, &free, &format), 1) == -1); // it's new
    CHECK(type == 2 && free == 8000 && format == 1);
    CHECK(Fetch(sceMcGetInfo(0, 0, &type, &free, &format), 1) == 0);
    CHECK(type == 2 && free == 8000 && format == 1);
    CHECK(Fetch(sceMcGetInfo(0, 0, nullptr, nullptr, nullptr), 1) == 0);
    // Only the first slot of the two ports has a card.
    for (const auto& [port, slot] : {std::pair(2, 0), {-1, 0}, {0, 1}, {1, 3}}) {
        CHECK(Fetch(sceMcGetInfo(port, slot, &type, &free, &format), 1) == -12);
        CHECK(type == 0 && free == 0 && format == 0);
        CHECK(Fetch(sceMcMkdir(port, slot, "/a"), 11) == -12);
    }
    CHECK(Fetch(sceMcUnformat(1, 0), 17) == 0 && Fetch(sceMcGetInfo(1, 0, &type, &free, &format), 1) == -2);
    CHECK(type == 2 && free == 0 && format == 0);
    CHECK(Fetch(sceMcFormat(1, 0), 16) == 0 && Fetch(sceMcGetInfo(1, 0, &type, &free, &format), 1) == 0);
    CHECK(type == 2 && free == 8000 && format == 1);
}

// Saves, loads and deletes as a game does.
static void TestSave() {
    std::vector<unsigned char> save(46080), loaded(save.size());
    for (size_t i = 0; i < save.size(); i++) {
        save[i] = static_cast<unsigned char>(i * 7 + i / 256);
    }
    const int size = static_cast<int>(save.size());
    int free = 0;
    CHECK(Fetch(sceMcGetDir(0, 0, "/made-up/save", 0, -1, nullptr), 13) == -4);
    CHECK(Fetch(sceMcMkdir(0, 0, "/made-up"), 11) == 0 && Fetch(sceMcMkdir(0, 0, "/made-up"), 11) == -4);
    int file = Fetch(sceMcOpen(0, 0, "/made-up/save", 0x202), 2);
    CHECK(file >= 0 && Fetch(sceMcWriteFast(file, save.data(), size), 27) == size);
    CHECK(Fetch(sceMcClose(file), 3) == 0);
    // The folder takes 1 KB in the outermost one, its three entries 2 KB, and the file 45 KB.
    CHECK(Fetch(sceMcGetInfo(0, 0, nullptr, &free, nullptr), 1) == 0 && free == 8000 - 1 - 2 - 45);

    Ps2Host::MemoryCardEntry entry;
    CHECK(Fetch(sceMcGetDir(0, 0, "/made-up/save", 0, 1, &entry), 13) == 1);
    CHECK(entry.size == save.size() && std::string(entry.name) == "save");
    file = Fetch(sceMcOpen(0, 0, "/made-up/save", 1), 2);
    CHECK(Fetch(sceMcRead(file, loaded.data(), size), 5) == size && loaded == save);
    CHECK(Fetch(sceMcSeek(file, -1, 2), 4) == size - 1 && Fetch(sceMcRead(file, loaded.data(), size), 5) == 1);
    CHECK(loaded[0] == save.back() && Fetch(sceMcWriteFast(file, save.data(), 1), 27) == -5);
    CHECK(Fetch(sceMcClose(file), 3) == 0);

    CHECK(Fetch(sceMcDelete(0, 0, "/made-up"), 15) == -6);
    CHECK(Fetch(sceMcDelete(0, 0, "/made-up/save"), 15) == 0 && Fetch(sceMcDelete(0, 0, "/made-up"), 15) == 0);
}

static void TestFolders() {
    Ps2Host::MemoryCardEntry entries[2];
    char path[1024];
    for (const char* name : {"/c", "/a", "/b"}) {
        CHECK(Fetch(sceMcMkdir(0, 0, name), 11) == 0);
    }
    CHECK(Fetch(sceMcGetDir(0, 0, "/*", 0, -1, nullptr), 13) == 3);
    CHECK(Fetch(sceMcGetDir(0, 0, "/*", 0, 2, entries), 13) == 2);
    CHECK(std::string(entries[0].name) == "a" && std::string(entries[1].name) == "b");
    CHECK(Fetch(sceMcGetDir(0, 0, "/*", 1, 2, entries), 13) == 1 && std::string(entries[0].name) == "c");
    CHECK(Fetch(sceMcGetDir(0, 0, "/*", 1, 2, entries), 13) == 0);
    CHECK(Fetch(sceMcGetDir(0, 0, "/*", 0, 1, entries), 13) == 1 && std::string(entries[0].name) == "a");

    CHECK(Fetch(sceMcGetEntSpace(0, 0, "/"), 18) == 1 && Fetch(sceMcGetEntSpace(0, 0, "/a"), 18) == 0);
    CHECK(Fetch(sceMcRename(0, 0, "/c", "d"), 19) == 0 && Fetch(sceMcRename(0, 0, "/a", "d"), 19) == -4);
    CHECK(Fetch(sceMcChdir(0, 0, "/d", path), 12) == 0 && std::string(path) == "/d");
    CHECK(Fetch(sceMcChdir(0, 0, "..", nullptr), 12) == 0 && Fetch(sceMcChdir(0, 0, "c", path), 12) == -4);
    CHECK(Fetch(sceMcFormat(0, 0), 16) == 0 && Fetch(sceMcGetDir(0, 0, "/*", 0, -1, nullptr), 13) == 0);
}

int main(int, char**) {
    const std::filesystem::path folder =
        std::filesystem::temp_directory_path() / ("memcard-test-" + std::to_string(SDL_GetPerformanceCounter()));
    TestRefusals();
    Ps2Host::SetMemoryCardFolder(folder.string().c_str());
    TestInfo();
    TestSave();
    TestFolders();
    std::filesystem::remove_all(folder);
    return sFailures == 0 ? 0 : 1;
}
