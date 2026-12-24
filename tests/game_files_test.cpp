// Loads files from a small made-up game with the game's own code: the file
// table, the read queue and the heaps.
#include <cstdint>
#include <string>

#include <SDL3/SDL_main.h>

#include "game/files.h"
#include "bindings/cri.h"
#include "made_up_game.h"
#include "copy/copy.h"

#include "game/decomp.h"

extern "C" {
#include "game/data.h"
#include "game/file_table.h"
#include "godhand/cDvd.h"
#include "godhand/heapArena.h"

void func_0030ECF8(int keep);
char* func_002A9648(void* heap, char* data, unsigned int size);
extern unsigned int D_00747A34;
}

static cDvd* const sQueue = &D_00583F20;

static const Bytes sFiles[] = {Pattern(5000, 1), Pattern(2048, 2), Pattern(33, 3), Pattern(4, 4)};

// abc/one.dat, abc/two.dat, objects/three.dat, top.bin, and none, which is empty.
static Bytes GameList() {
    const std::string names("abc\0one.dat\0two.dat\0objects\0three.dat\0top.bin\0none\0", 51);
    return MakeList(names, {{1, 0, 60},
                            {1, 20, 96},
                            {2, 38, 3, 4},
                            {2, 46, 9},
                            {3, 0, 0},
                            {2, 4, 0, 5000},
                            {2, 12, 1, 2048},
                            {3, 0, 0},
                            {2, 28, 2, 33},
                            {3, 0, 0}});
}

static bool Holds(const void* data, const Bytes& file) {
    return data != nullptr && std::memcmp(data, file.data(), file.size()) == 0;
}

static int Queue(const char* name, void** data, unsigned int priority = 0, unsigned int firstSector = 0) {
    return cDvd_ReadAlloc(sQueue, name, data, &D_00754210, 0, 0, firstSector, priority);
}

static int Blocks(const cHeap& heap) {
    int count = 0;
    for (const cHeapBlk* block = heap.head; block != nullptr; block = block->next) {
        count++;
    }
    return count;
}

static void TestNames() {
    int size = -1;
    char* table = reinterpret_cast<char*>(&D_00580D40);
    CHECK(FindEntryValue_1FF9C0(table, "abc/one.dat", &size, nullptr) == 0);
    CHECK(size == 5008); // in units of 16 bytes
    CHECK(FindEntryValue_1FF9C0(table, "ABC\\TWO.DAT", &size, nullptr) == 1);
    CHECK(size == 2048);
    CHECK(FindEntryValue_1FF9C0(table, "top.bin", nullptr, nullptr) == 3);
    CHECK(FindEntryValue_1FF9C0(table, "abc/none", &size, nullptr) == -1);
    CHECK(size == 0);
    // The first folder also goes by a name from the program.
    CHECK(FindEntryValue_1FF9C0(table, "another/one.dat", nullptr, nullptr) == 0);
    CHECK(cDvd_FileExist(sQueue, "objects/three.dat") == 1);
    CHECK(cDvd_FileExist(sQueue, "abc/three.dat") == 0);
    CHECK(cDvd_FileExist(sQueue, "nowhere/three.dat") == 0);
}

static void TestLoad() {
    void* data;
    int size;
    const int id = Game_LoadFile("abc/one.dat", &data, &size);
    CHECK(id != 0 && size == 5008);
    CHECK(Game_IsLoading(id));
    CHECK(reinterpret_cast<uintptr_t>(data) % 0x80 == 0);
    for (int frame = 0; frame < 10 && Game_IsLoading(id); frame++) {
        Game_UpdateFiles();
    }
    CHECK(!Game_IsLoading(id));
    CHECK(Holds(data, sFiles[0]));
    // The buffer is shrunk from whole sectors to the file's size.
    const cHeapBlk* block = static_cast<cHeapBlk*>(data) - 1;
    CHECK(cHeap_ownerOf(data) == D_003C3CF0);
    CHECK(block->usedSize == 5008 + sizeof(cHeapBlk));
    Game_FreeFile(data);

    CHECK(Game_LoadFile("missing", &data, &size) == 0);
    CHECK(data == nullptr && size == 0);

    // Into a buffer that isn't aligned.
    alignas(64) unsigned char buffer[4096 + 64];
    std::memset(buffer, 0xAA, sizeof(buffer));
    const int other = cDvd_ReadToBuffer(sQueue, const_cast<char*>("objects/three.dat"), buffer + 1, 0, 0, 0, 0);
    cDvd_CheckWait(sQueue, other);
    CHECK(Holds(buffer + 64, sFiles[2]));
    CHECK(buffer[63] == 0xAA && buffer[64 + 2048] == 0xAA);

    // From the second sector.
    CHECK(Queue("abc/one.dat", &data, 0, 1) != 0);
    cDvd_CheckWait(sQueue, sQueue->idCounter);
    CHECK(data != nullptr && std::memcmp(data, &sFiles[0][2048], 5000 - 2048) == 0);
    cHeap_free(&D_00754210, data);
}

static void TestQueue() {
    void* data[5];
    // The first starts at once. The rest wait, and the highest arg6C goes first.
    const int first = Queue("top.bin", &data[0]);
    const int low = Queue("abc/one.dat", &data[1], 1);
    const int high = Queue("abc/two.dat", &data[2], 0x80000000);
    const int middle = Queue("objects/three.dat", &data[3], 5);
    const int gone = Queue("top.bin", &data[4], 9);
    CHECK(cDvd_Check(sQueue, first) == 2);
    CHECK(cDvd_Check(sQueue, low) == 1);
    CHECK(cDvd_Check(sQueue, 0) == 0);
    CHECK(cDvd_cancel(sQueue, gone) == 1);
    CHECK(cDvd_cancel(sQueue, gone) == 0);
    CHECK(cDvd_Check(sQueue, gone) == 0);
    for (const int next : {high, middle, low}) {
        cDvd_step(sQueue);
        CHECK(cDvd_Check(sQueue, next) == 2);
    }
    cDvd_step(sQueue);
    CHECK(sQueue->cur == nullptr);
    CHECK(Holds(data[0], sFiles[3]) && Holds(data[1], sFiles[0]));
    CHECK(Holds(data[2], sFiles[1]) && Holds(data[3], sFiles[2]));
    // Cancelling a job leaves its buffer to the caller.
    for (void* each : data) {
        cHeap_free(&D_00754210, each);
    }

    // The queue has 32 places. When they're all taken, the next file makes it
    // read everything that's waiting first.
    void* many[33];
    for (void*& each : many) {
        CHECK(Queue("top.bin", &each) != 0);
    }
    for (int i = 0; i < 32; i++) {
        CHECK(Holds(many[i], sFiles[3]));
    }
    cDvd_CheckWait(sQueue, sQueue->idCounter);
    for (void* each : many) {
        CHECK(Holds(each, sFiles[3]));
        cHeap_free(&D_00754210, each);
    }

    // A file that can't be opened, here because every handle is in use, is
    // dropped, and the queue goes on.
    void* handles[16];
    for (void*& each : handles) {
        each = func_00323918(0, 0);
    }
    void* dropped;
    CHECK(Queue("top.bin", &dropped) == 0);
    CHECK(sQueue->cur == nullptr);
    for (void* each : handles) {
        ADXF_Close(each);
    }
    const int next = Queue("top.bin", &data[0]);
    CHECK(next != 0);
    cDvd_CheckWait(sQueue, next);
    CHECK(Holds(data[0], sFiles[3]));
    cHeap_free(&D_00754210, dropped);
    cHeap_free(&D_00754210, data[0]);
    CHECK(Queue("none", &data[0]) == 0);

    const int running = Queue("top.bin", &data[0]);
    Queue("top.bin", &data[1]);
    cDvd_cancelAll(sQueue);
    CHECK(cDvd_Check(sQueue, running) == 0);
    for (int i = 0; i < 4; i++) {
        cDvd_step(sQueue);
    }
    CHECK(sQueue->cur == nullptr);
    cHeap_free(&D_00754210, data[0]);
    cHeap_free(&D_00754210, data[1]);
}

static void TestHeap() {
    cHeap* heap = &D_00754230;
    const int before = Blocks(*heap);
    char* a = static_cast<char*>(_MemoryAlloc(1000, 16, heap));
    char* b = static_cast<char*>(_MemoryAlloc(1000, 0x80, heap));
    char* c = static_cast<char*>(_MemoryAlloc(1000, 16, heap));
    CHECK(a && b && c);
    CHECK(reinterpret_cast<uintptr_t>(b) % 0x80 == 0);
    CHECK(b >= a + 1000 && c >= b + 1000);
    CHECK(Blocks(*heap) == before + 3);

    // The space of a freed or shrunk block is used again.
    cHeap_free(heap, b);
    char* d = static_cast<char*>(_MemoryAlloc(900, 0x80, heap));
    CHECK(d == b);
    CHECK(func_002A9648(heap, d, 100) == d);
    CHECK(func_002A9648(heap, d, 200) == nullptr);
    char* e = static_cast<char*>(_MemoryAlloc(500, 16, heap));
    CHECK(e > d && e < c);

    CHECK(_MemoryAlloc(0, 16, heap) == nullptr);
    CHECK(_MemoryAlloc(0x7000000, 16, heap) == nullptr);
    CHECK(_MemoryAlloc(16, 16, &D_00754240) == nullptr); // an empty heap
    D_00747A34 = 0x80000;
    CHECK(_MemoryAlloc(16, 16, heap) == nullptr);
    D_00747A34 = 0;
    for (char* each : {c, a, e, d}) {
        cHeap_free(heap, each);
    }
    CHECK(Blocks(*heap) == before);
}

static bool TableConverts(Bytes list, size_t offset = 0, uint32_t value = 0x00545346) { // "FST"
    Put32(&list, offset, value);
    PathNode* nodes = ConvertFileTable(list.data(), static_cast<unsigned int>(list.size()));
    if (nodes != nullptr) {
        cHeap_free(cHeap_ownerOf(nodes), nodes);
    }
    return nodes != nullptr;
}

static void TestDamagedTable() {
    const Bytes list = GameList();
    const size_t entries = 16 + 51;
    const int before = Blocks(D_00754200);
    CHECK(TableConverts(list));
    CHECK(!TableConverts(Bytes(15)));
    CHECK(!TableConverts(list, 8, 0xFFFFFF));      // the names' offset
    CHECK(!TableConverts(list, 12, 0xFFFFFF));     // the entries' offset
    CHECK(!TableConverts(list, entries + 4, 51));  // a name after the names
    CHECK(!TableConverts(list, entries + 8, 61));  // a folder between two entries
    CHECK(!TableConverts(list, entries + 8, 120)); // a folder after the last entry
    CHECK(Blocks(D_00754200) == before);
    Copy::CloseGame();
    CHECK(!Game_StartFiles());
}

static bool DataLoads(const std::vector<Item>& changes) {
    Save("SLUS_215.03", MakeGameProgram(changes));
    std::string error;
    CHECK(Copy::OpenGame(sFolder.string(), &error));
    const bool loads = Game_LoadData() != 0;
    Copy::CloseGame();
    return loads;
}

static void TestDamagedData() {
    const uint32_t objects = 0x00300000;
    const auto change = [objects](const std::vector<uint32_t>& list) {
        return std::vector<Item>{{0x003C3CC4, Words({objects})}, {objects, Words(list)}};
    };
    CHECK(!Game_LoadData()); // no program
    CHECK(DataLoads({}));
    CHECK(DataLoads(change({0x601, 0x2A, 0xFFFF})));
    CHECK(D_003C3CC4[0] == 0x601 && D_003C3CC4[1] == 0x2A && D_003C3CC4[2] == 0xFFFF);
    CHECK(!DataLoads(change({0x601, 0x2B, 0xFFFF}))); // a place after the last
    CHECK(!DataLoads(change({0x701, 1, 0xFFFF})));    // an unknown kind
    CHECK(!DataLoads(change({0x601, 1})));            // no end
    CHECK(!DataLoads(change(std::vector<uint32_t>(200, 1))));
    CHECK(!DataLoads({{0x003C3CC4, Words({0x00F00000})}})); // nothing there
    CHECK(!DataLoads({{0x003C3BF8, Words({0, 0, 0, 0, 0, 0, 0})}}));
    CHECK(!DataLoads({{0x0044E030, Text(std::string(64, 'a'))}})); // too long
    CHECK(!DataLoads({{0x00450540, Bytes(8, 'a')}}));              // no end
}

int main(int, char**) {
    MakeFolder();
    Save("_DATA.AFS", MakeAfs({sFiles[0], sFiles[1], sFiles[2], sFiles[3], {}, {}, {}, {}, {}, {}}));
    Save("GODHAND.FST", GameList());
    Save("SLUS_215.03", MakeGameProgram());
    std::string error;
    CHECK(Copy::OpenGame(sFolder.string(), &error));
    CHECK(Game_StartFiles());
    TestNames();
    TestLoad();
    TestQueue();
    TestHeap();
    TestDamagedTable();
    TestDamagedData();
    return Finish();
}
