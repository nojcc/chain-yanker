// Checks the memory cards on made-up saves, in a folder of the test's own.
#include "ps2host/memory_card.h"

#include <filesystem>
#include <fstream>
#include <iterator>
#include <string>
#include <vector>

#include <SDL3/SDL.h>

#include "test.h"

using namespace Ps2Host;

static std::filesystem::path folder;

// Starts again with the cards that are there, as a program does.
static void Start() {
    SetMemoryCardFolder(folder.string().c_str());
    CHECK(CheckMemoryCard(0) == kMemoryCardChanged && CheckMemoryCard(0) == 0);
}

static void MakeCards() {
    folder =
        std::filesystem::temp_directory_path() / ("ps2host-" + std::to_string(SDL_GetPerformanceCounter())) / "cards";
    Start();
}

static void RemoveCards() {
    std::filesystem::remove_all(folder.parent_path());
}

static void WriteHost(const std::filesystem::path& path, const std::string& text) {
    std::ofstream(folder / path, std::ios::binary) << text;
}

static std::string ReadHost(const std::filesystem::path& path) {
    std::ifstream file(folder / path, std::ios::binary);
    return {std::istreambuf_iterator<char>(file), {}};
}

static bool IsOnHost(const std::filesystem::path& path) {
    return std::filesystem::exists(folder / path);
}

static int WriteCard(const char* name, const std::string& text, int card = 0) {
    const int file = OpenMemoryCardFile(card, name, kMemoryCardCreate | kMemoryCardWrite);
    if (file < 0) {
        return file;
    }
    const int written = WriteMemoryCardFile(file, text.data(), static_cast<int>(text.size()));
    const int closed = CloseMemoryCardFile(file);
    return written < 0 ? written : closed;
}

static std::string ReadCard(const char* name, int card = 0) {
    char text[4096];
    const int file = OpenMemoryCardFile(card, name, kMemoryCardRead);
    CHECK(file >= 0);
    const int length = ReadMemoryCardFile(file, text, sizeof(text));
    CHECK(length >= 0 && CloseMemoryCardFile(file) == 0);
    return std::string(text, length);
}

// The names that match, each with a slash after it.
static std::string List(const char* pattern, int first = 0, int count = 20) {
    MemoryCardEntry entries[20];
    const int found = ListMemoryCard(0, pattern, first, entries, count);
    std::string names;
    for (int i = 0; i < found; i++) {
        names += std::string(entries[i].name) + "/";
    }
    return found < 0 ? std::to_string(found) : names;
}

static void TestCards() {
    MemoryCardEntry entry;
    CHECK(CheckMemoryCard(0) == kNoMemoryCard && GetMemoryCardSpace(0) == kNoMemoryCard);
    CHECK(OpenMemoryCardFile(0, "/a", kMemoryCardCreate) == kNoMemoryCard);
    CHECK(FormatMemoryCard(0) == kNoMemoryCard);
    MakeCards();
    CHECK(CheckMemoryCard(-1) == kNoMemoryCard && CheckMemoryCard(2) == kNoMemoryCard);
    // The first use of a card does nothing but say so.
    CHECK(MakeMemoryCardFolder(1, "/first") == kMemoryCardChanged);
    CHECK(ListMemoryCard(1, "/*", 0, &entry, 1) == 0);
    // Looking at a card makes nothing on the host.
    CHECK(GetMemoryCardSpace(1) == 8000 && !std::filesystem::exists(folder.parent_path()));
    // Each has its own files, and they're there the next time.
    CHECK(WriteCard("/same", "one") == 0 && WriteCard("/same", "two", 1) == 0);
    Start();
    CHECK(CheckMemoryCard(1) == kMemoryCardChanged);
    CHECK(ReadCard("/same") == "one" && ReadCard("/same", 1) == "two");
    CHECK(ReadHost("1/same") == "one" && ReadHost("2/same") == "two");
    RemoveCards();
}

static void TestFiles() {
    MakeCards();
    char text[8] = "-------";
    CHECK(OpenMemoryCardFile(0, "/save", kMemoryCardRead) == kMemoryCardNoEntry);
    CHECK(OpenMemoryCardFile(0, "/save", kMemoryCardWrite) == kMemoryCardNoEntry);
    CHECK(WriteCard("/save", "0123456789") == 0 && ReadCard("/save") == "0123456789");

    int file = OpenMemoryCardFile(0, "/save", kMemoryCardRead);
    CHECK(file >= 0 && WriteMemoryCardFile(file, "x", 1) == kMemoryCardDenied);
    CHECK(ReadMemoryCardFile(file, text, 4) == 4 && std::string(text) == "0123---");
    CHECK(SeekMemoryCardFile(file, 2, 1) == 6 && ReadMemoryCardFile(file, text, 1) == 1 && text[0] == '6');
    CHECK(SeekMemoryCardFile(file, -3, 2) == 7 && ReadMemoryCardFile(file, text, 8) == 3 && text[0] == '7');
    CHECK(ReadMemoryCardFile(file, text, 8) == 0);
    CHECK(SeekMemoryCardFile(file, -100, 1) == 0 && SeekMemoryCardFile(file, 100, 0) == 100);
    CHECK(ReadMemoryCardFile(file, text, 8) == 0);
    CHECK(CloseMemoryCardFile(file) == 0 && CloseMemoryCardFile(file) == kMemoryCardNoEntry);
    CHECK(ReadMemoryCardFile(file, text, 1) == kMemoryCardNoEntry && ReadMemoryCardFile(-1, text, 1) == -4);
    CHECK(WriteMemoryCardFile(3, text, 1) == kMemoryCardNoEntry && SeekMemoryCardFile(3, 0, 0) == -4);

    // Without kMemoryCardCreate, the rest of the file stays. What's between its end and a write after it is zero.
    file = OpenMemoryCardFile(0, "/save", kMemoryCardWrite);
    CHECK(ReadMemoryCardFile(file, text, 1) == kMemoryCardDenied);
    CHECK(WriteMemoryCardFile(file, "ab", 2) == 2 && SeekMemoryCardFile(file, 1, 2) == 11);
    CHECK(WriteMemoryCardFile(file, "c", 1) == 1 && WriteMemoryCardFile(file, "", 0) == 0);
    CHECK(CloseMemoryCardFile(file) == 0 && ReadCard("/save") == std::string("ab23456789\0c", 12));
    CHECK(WriteCard("/save", "") == 0 && ReadCard("/save").empty());

    // Three can be open, and only one can write to the same file.
    const int first = OpenMemoryCardFile(0, "/a", kMemoryCardCreate | kMemoryCardRead);
    CHECK(WriteMemoryCardFile(first, "new", 3) == 3 && SeekMemoryCardFile(first, 0, 0) == 0);
    CHECK(ReadMemoryCardFile(first, text, 8) == 3 && text[0] == 'n');
    CHECK(OpenMemoryCardFile(0, "/a", kMemoryCardWrite) == kMemoryCardDenied);
    const int second = OpenMemoryCardFile(0, "/a", kMemoryCardRead);
    const int third = OpenMemoryCardFile(0, "/save", kMemoryCardRead);
    CHECK(first >= 0 && second >= 0 && third >= 0);
    CHECK(OpenMemoryCardFile(0, "/save", kMemoryCardRead) == kMemoryCardTooManyFiles);
    CHECK(CloseMemoryCardFile(second) == 0 && CloseMemoryCardFile(third) == 0 && CloseMemoryCardFile(first) == 0);
    CHECK(ReadCard("/a") == "new");

    const int open = OpenMemoryCardFile(0, "/a", kMemoryCardRead);
    CHECK(DeleteFromMemoryCard(0, "/a") == kMemoryCardDenied && CloseMemoryCardFile(open) == 0);
    CHECK(DeleteFromMemoryCard(0, "/a") == 0 && DeleteFromMemoryCard(0, "/a") == kMemoryCardNoEntry);
    CHECK(DeleteFromMemoryCard(0, "/") == kMemoryCardNoEntry);
    CHECK(RenameOnMemoryCard(0, "/save", "b") == 0 && List("/*") == "b/");
    CHECK(WriteCard("/c", "c") == 0 && RenameOnMemoryCard(0, "/b", "c") == kMemoryCardNoEntry);
    CHECK(RenameOnMemoryCard(0, "/none", "d") == kMemoryCardNoEntry);
    CHECK(RenameOnMemoryCard(0, "/b", "") == -4 && RenameOnMemoryCard(0, "/b", "x/y") == -4);
    CHECK(RenameOnMemoryCard(0, "/", "d") == kMemoryCardDenied && List("/*") == "b/c/");
    RemoveCards();
}

static void TestNames() {
    MakeCards();
    const struct {
        const char* name;
        const char* host;
    } names[] = {
        {"Plain-NAME_1 (2).x", "Plain-NAME_1 (2).x"},
        {"a:b\\c<d>e|f\"g", "a%3Ab%5Cc%3Cd%3Ee%7Cf%22g"},
        {"100%", "100%25"},
        {"%41", "%2541"},
        {".hidden", "%2Ehidden"},
        {"end.", "end%2E"},
        {"end ", "end%20"},
        {"\x83\x7F\xFF", "%83%7F%FF"},
        {"1234567890123456789012345678901", "1234567890123456789012345678901"},
    };
    for (const auto& [name, host] : names) {
        const std::string path = std::string("/") + name;
        CHECK(WriteCard(path.c_str(), name) == 0 && ReadCard(path.c_str()) == name);
        CHECK(ReadHost(std::filesystem::path("1") / host) == name);
        CHECK(List(path.c_str()) == path.substr(1) + "/");
        CHECK(DeleteFromMemoryCard(0, path.c_str()) == 0 && !IsOnHost(std::filesystem::path("1") / host));
    }
    for (const char* name : {"", "/", "/a*", "/a?", "/a\n", "/12345678901234567890123456789012"}) {
        CHECK(WriteCard(name, "") < 0 && MakeMemoryCardFolder(0, name) == kMemoryCardNoEntry);
        CHECK(DeleteFromMemoryCard(0, name) == kMemoryCardNoEntry);
    }
    // What this library wouldn't have named so isn't on the card.
    for (const char* host :
         {".DS_Store", "a%new", "%41", "%3a", "%", "%2", "\xC3\xA4", "12345678901234567890123456789012"}) {
        WriteHost(std::filesystem::path("1") / host, "");
    }
    CHECK(List("/*").empty() && GetMemoryCardSpace(0) == 8000);
    WriteHost("1/copied", "by hand");
    CHECK(List("/*") == "copied/" && ReadCard("/copied") == "by hand");
    RemoveCards();
}

static void TestFolders() {
    MakeCards();
    char path[kMemoryCardPathSize];
    CHECK(MakeMemoryCardFolder(0, "/folder") == 0 && IsOnHost("1/folder"));
    CHECK(MakeMemoryCardFolder(0, "/folder") == kMemoryCardNoEntry);
    CHECK(MakeMemoryCardFolder(0, "/folder/inside") == kMemoryCardDenied);
    CHECK(MakeMemoryCardFolder(0, "/none/inside") == kMemoryCardNoEntry);
    CHECK(WriteCard("/folder/file", "in it") == 0 && ReadHost("1/folder/file") == "in it");
    CHECK(WriteCard("/none/file", "") == kMemoryCardNoEntry && WriteCard("/folder/file/x", "") == kMemoryCardNoEntry);

    // A folder opens, but only to be closed.
    const int file = OpenMemoryCardFile(0, "/folder", kMemoryCardCreate | kMemoryCardRead);
    CHECK(file >= 0 && ReadMemoryCardFile(file, path, 1) == -5 && WriteMemoryCardFile(file, path, 1) == -5);
    CHECK(CloseMemoryCardFile(file) == 0 && ReadCard("/folder/file") == "in it");

    CHECK(ChangeMemoryCardFolder(0, ".", path) == 0 && std::string(path) == "/");
    CHECK(ChangeMemoryCardFolder(0, "folder", path) == 0 && std::string(path) == "/folder");
    CHECK(ReadCard("file") == "in it" && ReadCard("../folder/./file") == "in it" && List("*") == "./../file/");
    CHECK(ChangeMemoryCardFolder(0, "none", nullptr) == kMemoryCardNoEntry);
    CHECK(ChangeMemoryCardFolder(0, "file", nullptr) == kMemoryCardNotEmpty);
    CHECK(ChangeMemoryCardFolder(0, "../..", path) == 0 && std::string(path) == "/");

    CHECK(DeleteFromMemoryCard(0, "/folder") == kMemoryCardNotEmpty);
    CHECK(RenameOnMemoryCard(0, "/folder", "other") == 0 && ReadCard("/other/file") == "in it");
    // A file in it can be open, and is saved where it is then.
    const int kept = OpenMemoryCardFile(0, "/other/file", kMemoryCardCreate);
    CHECK(WriteMemoryCardFile(kept, "new", 3) == 3 && RenameOnMemoryCard(0, "/other/file", "file2") == 0);
    CHECK(RenameOnMemoryCard(0, "/other", "other2") == 0 && CloseMemoryCardFile(kept) == 0);
    CHECK(List("/other2/*") == "./../file2/" && ReadCard("/other2/file2") == "new" && List("/*") == "other2/");
    CHECK(RenameOnMemoryCard(0, "/other2", "other") == 0 && DeleteFromMemoryCard(0, "/other/file2") == 0);
    CHECK(DeleteFromMemoryCard(0, "/other/.") == -5 && RenameOnMemoryCard(0, "/other/..", "x") == -5);
    // What the host and this library leave there goes with the folder.
    WriteHost("1/other/.DS_Store", "");
    WriteHost("1/other/file%new", "");
    CHECK(DeleteFromMemoryCard(0, "/other") == 0 && !IsOnHost("1/other"));
    // What the player has put there doesn't, so the folder stays.
    CHECK(MakeMemoryCardFolder(0, "/folder") == 0);
    WriteHost("1/folder/a name that is too long for a card", "keep");
    CHECK(DeleteFromMemoryCard(0, "/folder") == kMemoryCardDenied);
    CHECK(ReadHost("1/folder/a name that is too long for a card") == "keep");
    RemoveCards();
}

static void TestList() {
    MakeCards();
    for (const char* name : {"/b1", "/a", "/b22", "/b2", "/c"}) {
        CHECK(WriteCard(name, name) == 0);
    }
    CHECK(MakeMemoryCardFolder(0, "/bf") == 0 && WriteCard("/bf/x", "1234") == 0);
    CHECK(List("/*") == "a/b1/b2/b22/bf/c/" && List("*") == List("/*"));
    CHECK(List("/b*") == "b1/b2/b22/bf/" && List("/b?") == "b1/b2/bf/" && List("/*2") == "b2/b22/");
    CHECK(List("/*2*") == "b2/b22/" && List("/?") == "a/c/" && List("/b2") == "b2/" && List("/d").empty());
    CHECK(List("/a?") == "a/"); // there can be nothing where the '?' is
    CHECK(List("/").empty() && List("/bf/*") == "./../x/" && List("/bf/x*") == "x/" && List("bf/x") == "x/");
    CHECK(List("/none/*") == "-4" && List("/a/*") == "-6");

    // In parts, and only counted.
    CHECK(List("/b*", 0, 3) == "b1/b2/b22/" && List("/b*", 3, 3) == "bf/" && List("/b*", 4, 3).empty());
    CHECK(List("/b*", 0, 0).empty());
    CHECK(ListMemoryCard(0, "/b*", 0, nullptr, -1) == 4 && ListMemoryCard(0, "/bf/*", 0, nullptr, -1) == 3);

    MemoryCardEntry entries[3];
    CHECK(sizeof(MemoryCardEntry) == 64);
    CHECK(ListMemoryCard(0, "/bf/*", 0, entries, 3) == 3);
    CHECK(entries[0].attributes == 0x8427 && entries[0].size == 0 && entries[1].attributes == 0x8427);
    CHECK(entries[2].attributes == 0x8497 && entries[2].size == 4 && std::string(entries[2].name) == "x");
    RemoveCards();
}

static void TestTimes() {
    MakeCards();
    CHECK(WriteCard("/save", "") == 0);
    // 1 January 2006, 00:30:15 in Japan, was still the day before in Greenwich.
    std::filesystem::last_write_time(folder / "1" / "save", std::chrono::file_clock::from_sys(std::chrono::sys_seconds(
                                                                std::chrono::seconds(1136043015))));
    MemoryCardEntry entry;
    CHECK(ListMemoryCard(0, "/save", 0, &entry, 1) == 1);
    const MemoryCardTime& time = entry.modified;
    CHECK(time.year == 2006 && time.month == 1 && time.day == 1);
    CHECK(time.hour == 0 && time.minute == 30 && time.second == 15);
    CHECK(entry.created.year >= 2025);
    RemoveCards();
}

static void TestSpace() {
    MakeCards();
    CHECK(GetMemoryCardSpace(0) == 8000 && CountFreeMemoryCardEntries(0, "/") == 0);
    // An empty file takes only its entry. Two of those fit in 1 KB.
    CHECK(WriteCard("/a", "") == 0 && GetMemoryCardSpace(0) == 7999 && CountFreeMemoryCardEntries(0, "/") == 1);
    CHECK(WriteCard("/b", "1") == 0 && GetMemoryCardSpace(0) == 7998 && CountFreeMemoryCardEntries(0, "/") == 0);
    CHECK(WriteCard("/b", std::string(1024, '-')) == 0 && GetMemoryCardSpace(0) == 7998);
    CHECK(WriteCard("/b", std::string(1025, '-')) == 0 && GetMemoryCardSpace(0) == 7997);
    // A folder takes 1 KB, and its entry another one here.
    CHECK(MakeMemoryCardFolder(0, "/f") == 0 && GetMemoryCardSpace(0) == 7995);
    CHECK(CountFreeMemoryCardEntries(0, "/f") == 0 && CountFreeMemoryCardEntries(0, "/a") < 0);

    // What's written counts before it's saved.
    const std::vector<char> data(7990 * 1024);
    int file = OpenMemoryCardFile(0, "/f/big", kMemoryCardCreate);
    CHECK(GetMemoryCardSpace(0) == 7994);
    CHECK(WriteMemoryCardFile(file, data.data(), 7990 * 1024) == 7990 * 1024 && GetMemoryCardSpace(0) == 4);
    CHECK(WriteMemoryCardFile(file, data.data(), 4 * 1024) == 4 * 1024 && GetMemoryCardSpace(0) == 0);
    CHECK(CloseMemoryCardFile(file) == 0 && GetMemoryCardSpace(0) == 0);
    // There's room for a second entry in the folder, but not for what's in it.
    CHECK(WriteCard("/f/small", "") == 0 && WriteCard("/f/third", "") == kMemoryCardFull);
    CHECK(MakeMemoryCardFolder(0, "/g") == kMemoryCardFull);
    CHECK(WriteCard("/f/small", "1") == kMemoryCardFull && ReadCard("/f/small").empty());

    // A file that no longer fits keeps what it had, and is closed.
    file = OpenMemoryCardFile(0, "/a", kMemoryCardRead | kMemoryCardWrite);
    CHECK(WriteMemoryCardFile(file, "1", 1) == kMemoryCardFull);
    CHECK(CloseMemoryCardFile(file) == kMemoryCardNoEntry && ReadCard("/a").empty());
    // Written again, a file can use the space that it had.
    CHECK(WriteCard("/b", std::string(2048, '+')) == 0 && WriteCard("/b", std::string(2049, '+')) == -3);
    CHECK(ReadCard("/b") == std::string(2048, '+'));
    file = OpenMemoryCardFile(0, "/b", kMemoryCardWrite);
    CHECK(SeekMemoryCardFile(file, 2147483647, 0) == 2147483647);
    CHECK(WriteMemoryCardFile(file, "1", 1) == kMemoryCardFull);
    RemoveCards();
}

// However saving ends, a file has the old contents or the new ones.
static void TestSafe() {
    MakeCards();
    CHECK(WriteCard("/save", "old") == 0);
    int file = OpenMemoryCardFile(0, "/save", kMemoryCardCreate);
    CHECK(WriteMemoryCardFile(file, "new", 3) == 3 && ReadHost("1/save") == "old");
    Start(); // as if the program had ended
    CHECK(ReadCard("/save") == "old" && CloseMemoryCardFile(file) == kMemoryCardNoEntry);

    // One that was interrupted while saving left its unfinished file.
    WriteHost("1/save%new", "ne");
    CHECK(ReadCard("/save") == "old" && List("/*") == "save/");
    CHECK(WriteCard("/save", "new") == 0 && ReadCard("/save") == "new" && !IsOnHost("1/save%new"));

    // Something is in the way, so it can't be saved.
    std::filesystem::create_directories(folder / "1" / "save%new" / "x");
    CHECK(WriteCard("/save", "newer") == kMemoryCardDenied && ReadCard("/save") == "new");
    CHECK(WriteCard("/other", "") == 0);
    RemoveCards();
}

static void TestFormat() {
    MakeCards();
    CHECK(MakeMemoryCardFolder(0, "/f") == 0 && WriteCard("/f/a", "a") == 0 && WriteCard("/b", "b") == 0);
    CHECK(CheckMemoryCard(1) == kMemoryCardChanged && WriteCard("/b", "2", 1) == 0);
    std::filesystem::create_directories(folder / "elsewhere");
    WriteHost("elsewhere/kept", "kept");
    std::error_code failure;
    std::filesystem::create_directory_symlink(folder / "elsewhere", folder / "1" / "link", failure);
    CHECK(failure || List("/link/*") == "./../kept/");
    CHECK(ChangeMemoryCardFolder(0, "/f", nullptr) == 0);
    const int file = OpenMemoryCardFile(0, "a", kMemoryCardRead);
    CHECK(FormatMemoryCard(0) == 0);
    CHECK(List("*").empty() && GetMemoryCardSpace(0) == 8000 && CloseMemoryCardFile(file) == kMemoryCardNoEntry);
    CHECK(ReadHost("elsewhere/kept") == "kept" && ReadCard("/b", 1) == "2");

    CHECK(WriteCard("/b", "b") == 0 && UnformatMemoryCard(0) == 0);
    CHECK(CheckMemoryCard(0) == kMemoryCardNotFormatted && List("/*") == "-2" && WriteCard("/b", "b") == -2);
    CHECK(FormatMemoryCard(0) == 0 && CheckMemoryCard(0) == 0 && List("/*").empty());
    RemoveCards();
}

int main(int argc, char** argv) {
    const TestCase cases[] = {{"cards", TestCards},     {"files", TestFiles}, {"names", TestNames},
                              {"folders", TestFolders}, {"list", TestList},   {"times", TestTimes},
                              {"space", TestSpace},     {"safe", TestSafe},   {"format", TestFormat}};
    return RunCase(cases, argc, argv);
}
