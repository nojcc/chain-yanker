// Makes small made-up games for the tests. Every name and table in them is made up
// too.
#ifndef TESTS_MADE_UP_GAME_H
#define TESTS_MADE_UP_GAME_H

#include <algorithm>
#include <bit>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <filesystem>
#include <random>
#include <string>
#include <utility>
#include <vector>

#include <SDL3/SDL.h>

using Bytes = std::vector<unsigned char>;

inline int sFailures;
inline std::filesystem::path sFolder;

#define CHECK(condition)                                                                                               \
    do {                                                                                                               \
        if (!(condition)) {                                                                                            \
            std::fprintf(stderr, "%s:%d: failed: %s\n", __FILE__, __LINE__, #condition);                               \
            sFailures++;                                                                                               \
        }                                                                                                              \
    } while (0)

inline void Put32(Bytes* data, size_t offset, uint32_t value) {
    for (int i = 0; i < 4; i++) {
        (*data)[offset + i] = static_cast<unsigned char>(value >> (8 * i));
    }
}

inline Bytes Pattern(size_t size, unsigned char seed) {
    Bytes data(size);
    for (size_t i = 0; i < size; i++) {
        data[i] = static_cast<unsigned char>(seed + i * 7 + i / 256);
    }
    return data;
}

// Each file starts on a sector, as on the disc. The space between is 0xEE, so a
// read that goes past the end of a file shows.
inline Bytes MakeAfs(const std::vector<Bytes>& files) {
    Bytes data(2048, 0);
    std::memcpy(data.data(), "AFS", 4);
    Put32(&data, 4, static_cast<uint32_t>(files.size()));
    for (size_t i = 0; i < files.size(); i++) {
        Put32(&data, 8 + i * 8, static_cast<uint32_t>(data.size()));
        Put32(&data, 12 + i * 8, static_cast<uint32_t>(files[i].size()));
        data.insert(data.end(), files[i].begin(), files[i].end());
        data.resize((data.size() + 2047) / 2048 * 2048, 0xEE);
    }
    return data;
}

struct Entry {
    unsigned char type;
    uint32_t name;
    uint32_t value;
    uint32_t size = 0;
};

inline Bytes MakeList(std::string names, const std::vector<Entry>& entries) {
    Bytes data(16);
    names.resize((names.size() + 3) / 4 * 4); // the entries start on a word
    std::memcpy(data.data(), "FST", 4);
    Put32(&data, 4, 0x3F800000);
    Put32(&data, 8, 16);
    Put32(&data, 12, static_cast<uint32_t>(16 + names.size()));
    data.insert(data.end(), names.begin(), names.end());
    for (const Entry& entry : entries) {
        const size_t offset = data.size();
        data.resize(offset + 12);
        data[offset] = entry.type;
        const uint32_t units = (entry.size + 15) / 16;
        data[offset + 1] = static_cast<unsigned char>(units >> 16);
        data[offset + 2] = static_cast<unsigned char>(units);
        data[offset + 3] = static_cast<unsigned char>(units >> 8);
        Put32(&data, offset + 4, entry.name);
        Put32(&data, offset + 8, entry.value);
    }
    return data;
}

// A list of files, which can be in folders. A file's number in the archive is its place
// here.
inline Bytes MakeListOf(const std::vector<std::pair<std::string, uint32_t>>& files) {
    std::string names;
    std::vector<Entry> entries;
    const auto addName = [&names](const std::string& name) {
        const uint32_t offset = static_cast<uint32_t>(names.size());
        names += name + '\0';
        return offset;
    };
    // The folders to add, each with the entry that has to say where it starts.
    std::vector<std::pair<std::string, size_t>> folders = {{"", 0}};
    for (size_t next = 0; next < folders.size(); next++) {
        const std::string folder = folders[next].first;
        if (next > 0) {
            entries[folders[next].second].value = static_cast<uint32_t>(entries.size() * 12);
        }
        std::vector<std::string> inside;
        for (size_t i = 0; i < files.size(); i++) {
            const std::string& path = files[i].first;
            if (path.compare(0, folder.size(), folder) != 0) {
                continue;
            }
            const std::string rest = path.substr(folder.size());
            const size_t slash = rest.find('/');
            if (slash == std::string::npos) {
                entries.push_back({2, addName(rest), static_cast<uint32_t>(i), files[i].second});
                continue;
            }
            const std::string name = rest.substr(0, slash);
            bool isKnown = false;
            for (const std::string& each : inside) {
                isKnown = isKnown || each == name;
            }
            if (!isKnown) {
                inside.push_back(name);
                folders.push_back({folder + name + "/", entries.size()});
                entries.push_back({1, addName(name), 0});
            }
        }
        entries.push_back({3, 0, 0});
    }
    return MakeList(names, entries);
}

// Something in a program's memory, and its address.
using Item = std::pair<uint32_t, Bytes>;

inline Bytes MakeProgram(const std::vector<Item>& items) {
    Bytes data(52 + items.size() * 32);
    const unsigned char start[] = {0x7F, 'E', 'L', 'F', 1, 1, 1, 0, 0, 0, 0, 0, 0, 0, 0, 0, 2, 0, 8, 0, 1};
    std::memcpy(data.data(), start, sizeof(start));
    Put32(&data, 28, 52);
    data[42] = 32;
    data[44] = static_cast<unsigned char>(items.size());
    for (size_t i = 0; i < items.size(); i++) {
        const uint32_t size = static_cast<uint32_t>(items[i].second.size());
        const uint32_t fields[] = {1, static_cast<uint32_t>(data.size()), items[i].first, items[i].first, size, size};
        for (size_t j = 0; j < 6; j++) {
            Put32(&data, 52 + i * 32 + j * 4, fields[j]);
        }
        data.insert(data.end(), items[i].second.begin(), items[i].second.end());
    }
    return data;
}

inline Bytes Words(const std::vector<uint32_t>& words) {
    Bytes data(words.size() * 4);
    for (size_t i = 0; i < words.size(); i++) {
        Put32(&data, i * 4, words[i]);
    }
    return data;
}

inline Bytes Text(const std::string& text) {
    Bytes data(text.begin(), text.end());
    data.push_back(0);
    return data;
}

// What the game's code uses from its program, by address.

inline std::string StartupFile(int i) {
    return "start/file" + std::to_string(i) + ".bin";
}

// The file of an object. Folders are k0 to k6, and the digits are letters.
constexpr const char* kDigits = "abcdefghijklmnop";
inline std::string ObjectFile(int id) {
    const std::string folder = "k" + std::to_string(id >> 8);
    return folder + "/" + folder + kDigits[id >> 4 & 15] + kDigits[id & 15] + ".dat";
}

// The object that the startup loads besides the player, and its place.
constexpr uint32_t kObject = 0x35F;
constexpr uint32_t kObjectPlace = 5;
constexpr const char* kFont = "font/one.tm2";
constexpr const char* kOtherFont = "font/two.tm2";

// The buttons that set each bit of the game's pad record: one, or two of them.
inline std::vector<uint32_t> PadTable(bool isJapanese) {
    std::vector<uint32_t> table(64);
    for (uint32_t i = 0; i < 64; i++) {
        table[i] = isJapanese ? 1u << (i * 5 + 3) % 24 : 1u << i % 24;
        if (i >= 48) {
            table[i] = 1u << 9 | 1u << 11;
        }
    }
    return table;
}

// The bits that these buttons set.
inline unsigned long long PadBits(uint32_t held, bool isJapanese = false) {
    unsigned long long bits = 0;
    const std::vector<uint32_t> table = PadTable(isJapanese);
    for (size_t i = 0; i < table.size(); i++) {
        if (table[i] & held) {
            bits |= 1ull << i;
        }
    }
    return bits;
}

// The colours of debug text.
inline std::vector<uint32_t> TextColors() {
    std::vector<uint32_t> colors(8);
    for (uint32_t i = 0; i < 8; i++) {
        colors[i] = 0x80000000 | (0x80 - i * 8) | (0x10 + i * 8) << 8 | 0x40 << 16;
    }
    return colors;
}

// Where a layout for this language is. The first one is for any language.
inline std::string LayoutFile(const std::string& name, int language) {
    return "lay/" + std::to_string(language) + "/" + name + ".l";
}
constexpr const char* kLayoutTag = "SET";

// A room's file, and what the sizes of its lists of objects are called in it.
constexpr int kTitleRoom = 0x20, kFirstRoom = 0x100;
constexpr int kPlacesFile = 10; // the number of the startup file with the places where rooms start
inline std::string RoomFile(int room) {
    char path[0x40];
    std::snprintf(path, sizeof(path), "area%x/%x-%02x.r", room >> 8, room >> 8, room & 0xFF);
    return path;
}
constexpr const char *kSizesTag = "NUM", *kAreasTag = "AR1";
constexpr const char *kEnemiesTag = "EN", *kObjectsTag = "OB";
// And what its scenery is called, the textures and the models in that, and its lights.
constexpr const char* kSceneryTag = "ALL";
constexpr const char* kTexturesTag = "PIC";
constexpr const char* kOtherTexturesTag = "OLD";
constexpr const char* kModelsTag = "MOD";
constexpr const char* kLightsTag = "LIT";
constexpr const char* kLightsFormat = "lit1";                 // what the lights start with
constexpr const char *kFloorTag = "GND", *kGroundTag = "GRD"; // the floors, and the one part that they have here
// The player's model and textures in his file, and the names of his meshes: one that some clothes don't have, the
// first, four for each hand, and others.
constexpr const char *kBodyTag = "BOD", *kSkinTag = "SKN";
constexpr const char* kPlayerMeshes[] = {"cape",   "first",  "left1",  "left2",  "left3",  "left4",  "right1", "right2",
                                         "right3", "right4", "shoes0", "shoes2", "shoes4", "shoes5", "shoes7"};

constexpr const char* kBankTag = "NSE"; // what a bank of effects starts with

constexpr int kSoundRate = 48000;
// What a key to the music is made from.
constexpr const char* kKeyWord = "made up";

// The table that a key is worked out with: 1,024 numbers of the C library's kind of random.
inline std::vector<short> KeyTable() {
    std::vector<short> table(1024);
    uint32_t next = 1;
    for (short& number : table) {
        next = next * 1103515245 + 12345;
        number = static_cast<short>(next >> 16 & 0x7FFF);
    }
    return table;
}

// Where the tables of music and the archives with it are, by number.
inline std::string MusicTableFile(int number) {
    return "tune/l" + std::to_string(number) + ".bin";
}
inline std::string MusicFile(int number) {
    return "tune/a" + std::to_string(number) + ".afs";
}

// For each volume, how much quieter it is than the loudest, in tenths of a decibel.
inline std::vector<short> VolumeTable() {
    std::vector<short> table(128);
    for (int i = 0; i < 128; i++) {
        table[static_cast<size_t>(i)] = static_cast<short>(i == 0 ? -999 : (i - 127) * 3);
    }
    return table;
}

// For each character, a bit that says whether it's an upper-case letter.
inline Bytes CharacterTable() {
    Bytes table(256);
    std::fill(table.begin() + 'A', table.begin() + 'Z' + 1, static_cast<unsigned char>(1));
    return table;
}

inline Bytes Shorts(const std::vector<short>& values) {
    Bytes data(values.size() * 2);
    std::memcpy(data.data(), values.data(), data.size());
    return data;
}

// Where the movies are: the one at the start, the credits, three more, and the credits for every
// language but Japanese.
inline std::string MovieFile(int number) {
    return "film/" + std::to_string(number) + ".m";
}

// The size of the screen: its width, the same as a float, a number that nothing uses, and the same two for its height.
inline Item ScreenSize(uint32_t width, uint32_t height) {
    return {0x003C1180, Words({width, std::bit_cast<uint32_t>(static_cast<float>(width)), 0, height,
                               std::bit_cast<uint32_t>(static_cast<float>(height))})};
}

// Where the game's program has its data. The last of its code is just before that.
constexpr uint32_t kCodeStart = 0x003BBF00, kDataStart = 0x003BBF80, kDataEnd = 0x00460BA0;

// The methods of scenery that the port has, by their numbers. Each has 8 bytes, and the last 4 are its address.
inline Bytes SceneryMethods() {
    const uint32_t methods[] = {0,          0,          0x0014A3E8, 0,          0x0014AAB8, 0, 0x00319848,
                                0x0014E4C8, 0x003187D8, 0x0014E928, 0x00318B58, 0,          0, 0};
    std::vector<uint32_t> words;
    for (const uint32_t method : methods) {
        words.insert(words.end(), {0, method});
    }
    return Words(words);
}

// The methods of the player, or of the pieces that hang at his waist. The last three are his own.
inline Bytes PlayerMethods(uint32_t isHidden, uint32_t start, uint32_t move) {
    const uint32_t methods[] = {0,        0,          0x0014A3E8, 0,          0x0014AAB8, 0x0014AC90,
                                isHidden, 0x0014E4C8, start,      0x0014E928, move};
    std::vector<uint32_t> words;
    for (const uint32_t method : methods) {
        words.insert(words.end(), {0, method});
    }
    return Words(words);
}

// The changes take the place of what this program has at the same addresses.
inline const char* const kMotionFormat = "move";

inline Bytes MakeGameProgram(const std::vector<Item>& changes = {}) {
    std::vector<Item> items;
    uint32_t next = 0x00430000;
    const auto addText = [&](const std::string& text) {
        items.push_back({next, Text(text)});
        next += 0x100;
        return next - 0x100;
    };
    std::vector<uint32_t> files = {0}, folders;
    for (int i = 1; i <= 10; i++) {
        files.push_back(addText(StartupFile(i)));
    }
    for (int i = 0; i < 7; i++) {
        folders.push_back(addText("k" + std::to_string(i)));
    }
    const std::string digits = kDigits;
    std::vector<uint32_t> buttons = PadTable(true);
    for (const uint32_t button : PadTable(false)) {
        buttons.push_back(button);
    }
    const uint32_t objects = next;
    next += 0x100;
    // Room for variables that the game only reaches through a pointer in its program.
    const auto place = [](uint32_t number) { return 0x00800000 + number * 0x20000; };
    const std::vector<Item> tables = {
        {0x003C3BC8, Words(files)},
        {0x003C3BF8, Words(folders)},
        {0x003C3C18, Bytes(digits.begin(), digits.end())},
        {0x003C3CC4, Words({objects})},
        {objects, Words({kObject, kObjectPlace, 0xFFFF})},
        // A Mersenne Twister that isn't seeded, with the values of the C++ library's.
        {0x003C3D08, Words({static_cast<uint32_t>(std::mt19937::state_size + 1)})},
        {0x003C3D10, Words({0, static_cast<uint32_t>(std::mt19937::xor_mask)})},
        {0x003C3D50, Words(buttons)},
        {0x0042C6B0, Text("Another")},
        {0x0042C6B8, Text("_DATA.AFS")},
        {0x0042C6C8, Text("GODHAND.FST")},
        {0x0042C750, Text("\\|")},
        {0x0044E030, Text(std::string("/") + kFont)},
        {0x0044E040, Text(std::string("/") + kOtherFont)},
        {0x00450540, Text("table")},
        {0x0044AD58, Text("table")},
        // The table of rooms. The functions are the module's in the original, so there's nothing at these addresses.
        {0x003C26C0, Words({0xFFFF0000 | kTitleRoom, 0x00112230, 0x00112240, 0x00112250, 1, 0xFFFF0000 | kFirstRoom,
                            0x00112260, 0x00112270, 0x00112280, 1, 0xFFFF})},
        {0x00450EC0, Text("area%x/%x-%02x.r")},
        {0x0044AD60, Text(kSizesTag)},
        {0x0044AD68, Text(kEnemiesTag)},
        {0x0044AD70, Text(kObjectsTag)},
        {0x00450AF8, Text("f%d")},
        {0x003C3B60, Words(TextColors())},
        {0x00450EF0, Text(kSceneryTag)},
        {0x00450EF8, Text(kTexturesTag)},
        {0x00450F00, Text(kOtherTexturesTag)},
        {0x00450F08, Text(kModelsTag)},
        {0x00450CE8, SceneryMethods()},
        {0x0041DBB0, Words({0, 0, 0, 0x00139090, 0, 0x00139C88})},             // the methods of the player's camera
        {0x003BD890, Words({0x3F800000, 0x3F800000, 0x3F800000, 0x3F800000})}, // the colour that scenery starts with
        {0x003BD8C0, Words({0, 0, 0x3F800000, 0})},                            // where the front of scenery is
        {0x0044D248, Text(kLightsTag)},
        {0x0044D250, Text("")},
        {0x0044D258, Text(kLightsFormat)},
        {0x0044D260, Text(kAreasTag)},
        {0x0044D268, Text("AR2")},
        ScreenSize(512, 448),
        {0x003C2380, Words({place(0), place(1), place(2)})},
        {0x003C23A4, Words({place(3)})},
        {0x003C2558, Words({place(4)})},
        {0x003C2648, Words({place(5), place(7)})},
        {0x003C2F84, Words({place(6)})},
        {0x003C2FB0, Words({place(8)})},
        // Tables of addresses, with the ones that the port has: functions, and the heaps for a movie's buffers.
        {0x0044D1C8, Words({0, 0, 0, 0, 0, 0x002D5610, 0, 0})},
        {0x003F2810, Words({0, 0x0037D310})},
        {0x0044B288, Words({0x00754220, 0x00754210})},
        {0x0045F039, CharacterTable()},
        {0x0044ACF0, Text("f%d")},
        {0x0041ECC0, Text("ab%d,%d")},
        {0x0041ECD8, Text("%d-%d-%d-%d")},
        {0x0041ED08, Text("c%04X,%X")},
        {0x0041ED28, Text("d%04X,%X")},
        {0x0041ED48, Text("e%04X,%X")},
    };
    items.insert(items.end(), tables.begin(), tables.end());
    const uint32_t formats[] = {0x0044AF80, 0x0044AF90, 0x0044AFA8, 0x0044AFC0, 0x0044AFD8, 0x0044AFF0, 0x0044B008};
    for (int i = 0; i < 7; i++) {
        items.push_back({formats[i], Text(LayoutFile("%s", i))});
    }
    const std::vector<Item> layouts = {
        {0x003BD880, Words({0x40A00000, 0x40C00000, 0x40E00000, 0x41000000})},
        {0x0044E050, Words(std::vector<uint32_t>(16, 0x3E800000))},
        {0x0044AF70, Text(kLayoutTag)},
        {0x0044AF78, Text("")},
        {0x0044CE20, Text(kKeyWord)},
        {0x00456080, Shorts(KeyTable())},
        {0x003F2060, Shorts(VolumeTable())},
        {0x0044D070, Text("")},
        {0x0044D078, Text("tune/l%d.bin")},
        {0x0044D088, Text("tune/p%d.bin")},
        {0x0044D0B0, Text("tune/a%d.afs")},
        {0x0044D0C0, Text("tune/s%d.afs")},
        {0x0044D0D8, Text("tune/%s.afs")},
    };
    items.insert(items.end(), layouts.begin(), layouts.end());
    const std::vector<Item> player = {
        {0x0041D220, PlayerMethods(0x00107F20, 0x00107F58, 0x00108AB0)},
        {0x0041B6A0, PlayerMethods(0x001004C8, 0x00100378, 0x00100530)},
        {0x0041B808, Text(kBodyTag)},
        {0x0041B810, Text(kSkinTag)},
        {0x0041B818, Text("SK2")},
        {0x0041B820, Text("SK3")},
        {0x0041D418, Text(kFloorTag)},
        {0x0041D420, Text(kGroundTag)},
        {0x0041EE40, Text(kMotionFormat)},
        {0x0041EE48, Words({1, 2, 0})},                      // the axis after x, y and z
        {0x003BD8A0, Words({0x3F800000, 0, 0, 0x3F800000})}, // the axis that a knee bends around
        // The axis of a bone's extra turn
        {0x003BD8B0, Words({0, 0x3F800000, 0, 0})},
    };
    items.insert(items.end(), player.begin(), player.end());
    for (uint32_t i = 0; i < std::size(kPlayerMeshes); i++) {
        items.push_back({0x0041B828 + i * 8, Text(kPlayerMeshes[i])});
    }
    std::vector<uint32_t> banks;
    for (int i = 0; i < 7; i++) {
        banks.push_back(addText("b" + std::to_string(i)));
    }
    const std::vector<Item> effects = {
        {0x003C3100, Words(banks)},       {0x0044CE28, Text("first")},  {0x0044CE30, Text("third")},
        {0x0044CF68, Text("noise/%s.x")}, {0x0044CFB8, Text(kBankTag)}, {0x0044D010, Text("%s-%d")},
        {0x0044D018, Text("%s_%d")},
    };
    items.insert(items.end(), effects.begin(), effects.end());
    const uint32_t movies[] = {0x0044B290, 0x0044B2A8, 0x0044B2B8, 0x0044B2D0, 0x0044B2E0, 0x0044B2F0};
    for (int i = 0; i < 6; i++) {
        items.push_back({movies[i], Text(MovieFile(i))});
    }
    for (const uint32_t address : {0x0044D160, 0x0044D170, 0x0044D178, 0x0044D188}) {
        items.push_back({address, Text("film")});
    }
    items.insert(items.end(), changes.begin(), changes.end());
    Bytes data(kDataEnd - kCodeStart);
    std::fill_n(data.begin(), kDataStart - kCodeStart, static_cast<unsigned char>(0xCC));
    for (const auto& [address, bytes] : items) {
        std::copy(bytes.begin(), bytes.end(), data.begin() + (address - kCodeStart));
    }
    return MakeProgram({{kCodeStart, data}});
}

inline void Append(Bytes* data, const Bytes& more) {
    data->insert(data->end(), more.begin(), more.end());
}

// A copy to video memory in a T32 file: the values of the chip's registers for it, then the pixels.
inline Bytes MakeUpload(uint32_t format, uint32_t bufferWidth, uint32_t width, uint32_t height, const Bytes& pixels) {
    const uint32_t units = static_cast<uint32_t>(pixels.size() / 16);
    Bytes data = Words({4,
                        0x10000000,
                        0xE,
                        0, // four registers
                        0,
                        bufferWidth << 16 | format << 24,
                        0x50,
                        0, // BITBLTBUF
                        0,
                        0,
                        0x51,
                        0, // TRXPOS
                        width,
                        height,
                        0x52,
                        0, // TRXREG
                        0,
                        0,
                        0x53,
                        0, // TRXDIR
                        units | 0x8000,
                        0x08000000,
                        0,
                        0}); // pixels
    Append(&data, pixels);
    return data;
}

// A T32 file: the copy of its pictures, and one for each palette. All the pictures are the same
// one here, whose size is in powers of two.
inline Bytes MakePrepared(int widthPower, int heightPower, int bits, const Bytes& image,
                          const std::vector<Bytes>& palettes) {
    const uint32_t count = static_cast<uint32_t>(palettes.size()), format = bits == 8 ? 0x13 : 0x14;
    const uint32_t bufferWidth = widthPower < 6 ? 1 : 1u << (widthPower - 6);
    const uint32_t images = (0x20 + count * 0x18 + 15) / 16 * 16;
    const uint32_t cluts = images + 0x10 + static_cast<uint32_t>(image.size());
    Bytes data = Words({count, 0, images, cluts, 1 | count << 16, 0, 0, 0});
    data.resize(images);
    for (uint32_t i = 0; i < count; i++) {
        const uint32_t width = static_cast<uint32_t>(widthPower), height = static_cast<uint32_t>(heightPower);
        Put32(&data, 0x20 + i * 0x18, bufferWidth << 14 | format << 20 | width << 26 | height << 30);
        Put32(&data, 0x24 + i * 0x18, height >> 2 | 1u << 2 | 1u << 29);
    }
    Append(&data, Words({0, 0x10, 0, 0}));
    Append(&data, image);
    uint32_t start = count * 0x10;
    for (const Bytes& palette : palettes) {
        Append(&data, Words({0, start, 0, 0}));
        start += static_cast<uint32_t>(palette.size());
    }
    for (const Bytes& palette : palettes) {
        Append(&data, palette);
    }
    return data;
}

// Files one after the other, each with a name of up to three letters.
inline Bytes MakeNamedPack(const std::vector<std::pair<std::string, Bytes>>& files) {
    const size_t start = (4 + files.size() * 8 + 15) / 16 * 16;
    Bytes data(start);
    Put32(&data, 0, static_cast<uint32_t>(files.size()));
    for (size_t i = 0; i < files.size(); i++) {
        const std::string& name = files[i].first;
        data.resize((data.size() + 15) / 16 * 16);
        Put32(&data, 4 + i * 4, static_cast<uint32_t>(data.size()));
        std::memcpy(&data[4 + files.size() * 4 + i * 4], name.c_str(), std::min<size_t>(name.size(), 3));
        Append(&data, files[i].second);
    }
    return data;
}

// The same with one name for all of them, so that they have a number each.
inline Bytes MakePack(const std::vector<Bytes>& files, const std::string& tag) {
    std::vector<std::pair<std::string, Bytes>> named;
    for (const Bytes& file : files) {
        named.push_back({tag, file});
    }
    return MakeNamedPack(named);
}

// How many objects a made-up room has space for: scenery, and others.
constexpr uint32_t kSceneryCount = 3, kObjectCount = 5;

// A room's file with nothing in the room.
inline Bytes MakeRoom() {
    return MakePack({Words({kSceneryCount | kObjectCount << 16, 0x2000, 0, 0x4000, 2 | 4 << 16})}, kSizesTag);
}

// A TIM2 file with one picture. The type is 4 for 16 colours and 5 for 256.
inline Bytes MakeImage(int type, int width, int height, const Bytes& pixels, const Bytes& palette,
                       bool aligned = false) {
    const size_t start = aligned ? 0x80 : 0x10;
    Bytes data(start + 0x30);
    std::memcpy(data.data(), "TIM2", 4);
    data[4] = 4;
    data[5] = aligned;
    data[6] = 1;
    Put32(&data, start, static_cast<uint32_t>(0x30 + pixels.size() + palette.size()));
    Put32(&data, start + 4, static_cast<uint32_t>(palette.size()));
    Put32(&data, start + 8, static_cast<uint32_t>(pixels.size()));
    data[start + 12] = 0x30;
    data[start + 14] = static_cast<unsigned char>(type == 4 ? 16 : 0);
    data[start + 15] = static_cast<unsigned char>(type == 4 ? 0 : 1);
    data[start + 0x13] = static_cast<unsigned char>(type);
    Put32(&data, start + 0x14, static_cast<uint32_t>(width | height << 16));
    data.insert(data.end(), pixels.begin(), pixels.end());
    data.insert(data.end(), palette.begin(), palette.end());
    return data;
}

inline std::string Save(const char* name, const Bytes& data) {
    const std::string path = (sFolder / name).string();
    CHECK(SDL_SaveFile(path.c_str(), data.data(), data.size()));
    return path;
}

inline void MakeFolder() {
    sFolder = std::filesystem::temp_directory_path() /
              ("chain-yanker-test-" + std::to_string(SDL_GetTicksNS()) + "-" + std::to_string(SDL_rand_bits()));
    std::filesystem::create_directories(sFolder);
}

// Deletes the folder. Returns what the test should exit with.
inline int Finish() {
    std::filesystem::remove_all(sFolder);
    if (sFailures) {
        std::fprintf(stderr, "%d checks failed\n", sFailures);
    }
    return sFailures ? 1 : 0;
}

#endif
