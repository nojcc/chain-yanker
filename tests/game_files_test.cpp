// Finds and reads files of a small made-up game with the game's own code, and uses its heaps and its queue.
#include <cstdint>
#include <string>
#include <vector>

#include <SDL3/SDL_main.h>

#include "bindings/cri.h"
#include "game_memory.h"
#include "made_up_game.h"
#include "copy/copy.h"

extern "C" {
#include "game/data.h"
#include "game/file_table.h"
#include "godhand/cDvd.h"
#include "godhand/cSnd.h"
#include "godhand/heapArena.h"

Ps2Host::Address<char> func_002A9648(Pointer<void> heap, Pointer<char> data, unsigned int size);
void cDvd_init(Pointer<cDvd> self);
void func_0030ECF8(int keep);
void cSndMemHeap_OpenRoot(Pointer<cSndMemHeap> heap, int start, int size);
void cSndMemHeap_Free(Pointer<cSndMemHeap> heap, int address);
void LoadAndWaitReady_1FFBF0(Pointer<PathTable> table, int name);
Ps2Host::Address<void> AllocSlotEntry_1FFC60(int unused, int name);
}

static unsigned int& D_00747A34 = At<unsigned int>(0x00747A34);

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

static int Queue(const char* name, Pointer<void>* data, unsigned int priority = 0, unsigned int firstSector = 0) {
    return cDvd_ReadAlloc(sQueue, MakeText(name), data, &D_00754210, 0, 0, firstSector, priority);
}

static int Blocks(const cHeap& heap) {
    int count = 0;
    for (const cHeapBlk* block = heap.head; block != nullptr; block = block->next) {
        count++;
    }
    return count;
}

static int Find(const char* path, int* size) {
    return FindEntryValue_1FF9C0(&D_00580D40, MakeText(path), size);
}

// The table as it is once it's loaded: the places in the file are addresses.
static void MakeTable() {
    const Bytes list = GameList();
    unsigned char* const data = Make<unsigned char>(list.size());
    std::copy(list.begin(), list.end(), data);
    const unsigned int* const head = reinterpret_cast<unsigned int*>(data);
    const unsigned int names = AddressOf(data) + head[2], nodes = AddressOf(data) + head[3];
    for (unsigned int node = nodes; node < AddressOf(data) + list.size(); node += sizeof(PathNode)) {
        unsigned int* const words = static_cast<unsigned int*>(PointerTo(node));
        words[1] += names;
        if (reinterpret_cast<const unsigned char*>(words)[0] == 1) {
            words[2] += nodes;
        }
    }
    D_00580D40.root = static_cast<PathNode*>(PointerTo(nodes));
    std::strcpy(D_00580D40.alias, "another");
}

static void TestNames() {
    MakeTable();
    Local<int> size;
    CHECK(Find("abc/one.dat", size.Get()) == 0);
    CHECK(*size == 5008); // in units of 16 bytes
    CHECK(Find("ABC\\TWO.DAT", size.Get()) == 1);
    CHECK(*size == 2048);
    CHECK(Find("top.bin", nullptr) == 3);
    CHECK(Find("abc/none", size.Get()) == -1);
    CHECK(*size == 0);
    // The first folder also goes by a name from the program.
    CHECK(Find("another/one.dat", nullptr) == 0);
    CHECK(cDvd_FileExist(sQueue, MakeText("objects/three.dat")) == 1);
    CHECK(cDvd_FileExist(sQueue, MakeText("abc/three.dat")) == 0);
    CHECK(cDvd_FileExist(sQueue, MakeText("nowhere/three.dat")) == 0);
}

// The game's own functions for its two files at the top of the disc.
static void TestReading() {
    LoadAndWaitReady_1FFBF0(&D_00580D40, AddressOf(MakeText("_DATA.AFS")));
    CHECK(func_00323000(0) == 3);
    const unsigned address = AllocSlotEntry_1FFC60(0, AddressOf(MakeText("GODHAND.FST"))).address;
    const Bytes list = GameList();
    CHECK(address != 0 && std::memcmp(PointerTo(address), list.data(), list.size()) == 0);
    cHeap_free(&D_00754200, PTR(void*, address));
}

static void TestQueue() {
    Pointer<void>* const data = Make<Pointer<void>>(5);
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
    for (int i = 0; i < 5; i++) {
        cHeap_free(&D_00754210, data[i]);
    }

    // The queue has 32 places. When they're all taken, the next file makes it
    // read everything that's waiting first.
    Pointer<void>* const many = Make<Pointer<void>>(33);
    for (int i = 0; i < 33; i++) {
        CHECK(Queue("top.bin", &many[i]) != 0);
    }
    for (int i = 0; i < 32; i++) {
        CHECK(Holds(many[i], sFiles[3]));
    }
    cDvd_CheckWait(sQueue, sQueue->idCounter);
    for (int i = 0; i < 33; i++) {
        CHECK(Holds(many[i], sFiles[3]));
        cHeap_free(&D_00754210, many[i]);
    }

    // A file that can't be opened, here because every handle is in use, is
    // dropped, and the queue goes on. The game keeps its list of files open.
    std::vector<int> handles;
    while (const int handle = func_00323918(0, 0)) {
        handles.push_back(handle);
    }
    CHECK(handles.size() == 15);
    Local<Pointer<void>> dropped;
    CHECK(Queue("top.bin", dropped.Get()) == 0);
    CHECK(sQueue->cur == nullptr);
    for (const int each : handles) {
        ADXF_Close(PTR(void*, each));
    }
    const int next = Queue("top.bin", &data[0]);
    CHECK(next != 0);
    cDvd_CheckWait(sQueue, next);
    CHECK(Holds(data[0], sFiles[3]));
    cHeap_free(&D_00754210, *dropped);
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

// The sound processor's memory, whose addresses are only numbers here.
static void TestSoundMemory() {
    cSndMemHeap* const heap = Make<cSndMemHeap>();
    cSndMemHeap_OpenRoot(heap, 0x5010, 0x100);
    CHECK(cSndMemHeap_Alloc(heap, 1) == 0x5010); // takes 16 bytes
    CHECK(cSndMemHeap_Alloc(heap, 0x20) == 0x5020);
    CHECK(cSndMemHeap_Alloc(heap, 0xC0) == 0x5040);
    CHECK(cSndMemHeap_Alloc(heap, 0x11) == 0);
    cSndMemHeap_Free(heap, 0x5020);
    CHECK(cSndMemHeap_Alloc(heap, 0x20) == 0x5020);
    CHECK(cSndMemHeap_Alloc(heap, 0x10) == 0x5100);
}

static char* Allocate(unsigned int size, unsigned int alignment, cHeap* heap) {
    return static_cast<char*>(PointerTo(_MemoryAlloc(size, alignment, heap).address));
}

static void TestHeap() {
    cHeap* heap = &D_00754230;
    const int before = Blocks(*heap);
    char* a = Allocate(1000, 16, heap);
    char* b = Allocate(1000, 0x80, heap);
    char* c = Allocate(1000, 16, heap);
    CHECK(a && b && c);
    CHECK(AddressOf(b) % 0x80 == 0);
    CHECK(b >= a + 1000 && c >= b + 1000);
    CHECK(Blocks(*heap) == before + 3);

    // The space of a freed or shrunk block is used again.
    cHeap_free(heap, b);
    char* d = Allocate(900, 0x80, heap);
    CHECK(d == b);
    CHECK(func_002A9648(heap, d, 100) == d);
    CHECK(func_002A9648(heap, d, 200) == nullptr);
    char* e = Allocate(500, 16, heap);
    CHECK(e > d && e < c);

    CHECK(Allocate(0, 16, heap) == nullptr);
    CHECK(Allocate(0x7000000, 16, heap) == nullptr);
    CHECK(Allocate(16, 16, &D_00754240) == nullptr); // an empty heap
    D_00747A34 = 0x80000;
    CHECK(Allocate(16, 16, heap) == nullptr);
    D_00747A34 = 0;
    for (char* each : {c, a, e, d}) {
        cHeap_free(heap, each);
    }
    CHECK(Blocks(*heap) == before);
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
    const uint32_t objects = 0x00438000;
    const auto change = [objects](const std::vector<uint32_t>& list) {
        return std::vector<Item>{{0x003C3CC4, Words({objects})}, {objects, Words(list)}};
    };
    CHECK(!Game_LoadData()); // no program
    // The data is loaded, the code isn't, and the other variables are cleared.
    unsigned& variable = At<unsigned>(0x00460E00);
    variable = 1;
    CHECK(DataLoads({{kDataStart, Words({0x01020304})}, {kDataEnd - 4, Words({0x05060708})}}));
    CHECK(At<unsigned>(kDataStart) == 0x01020304 && At<unsigned>(kDataEnd - 4) == 0x05060708);
    CHECK(At<unsigned>(kCodeStart) == 0 && At<unsigned>(kDataStart - 4) == 0 && variable == 0);
    CHECK(DataLoads(change({0x601, 0x2A, 0xFFFF})));
    CHECK(D_003C3CC4[0] == 0x601 && D_003C3CC4[1] == 0x2A && D_003C3CC4[2] == 0xFFFF);
    CHECK(!DataLoads(change({0x601, 0x2B, 0xFFFF}))); // a place after the last
    CHECK(!DataLoads(change({0x701, 1, 0xFFFF})));    // an unknown kind
    CHECK(!DataLoads(change({0x601, 1})));            // no end
    CHECK(!DataLoads(change(std::vector<uint32_t>(200, 1))));
    CHECK(!DataLoads({{0x003C3CC4, Words({0x00F00000})}})); // nothing there
    CHECK(!DataLoads({{0x003C3BF8, Words({0, 0, 0, 0, 0, 0, 0})}}));
    CHECK(!DataLoads({{0x0044E030, Text(std::string(64, 'a'))}})); // too long
}

int main(int, char**) {
    if (!StartPs2()) {
        return 1;
    }
    MakeFolder();
    Save("_DATA.AFS", MakeAfs({sFiles[0], sFiles[1], sFiles[2], sFiles[3], {}, {}, {}, {}, {}, {}}));
    Save("GODHAND.FST", GameList());
    Save("SLUS_215.03", MakeGameProgram());
    std::string error;
    CHECK(Copy::OpenGame(sFolder.string(), &error));
    CHECK(Game_LoadData());
    func_0030ECF8(0);
    cDvd_init(sQueue);
    TestNames();
    TestReading();
    TestQueue();
    TestSoundMemory();
    TestHeap();
    Copy::CloseGame();
    TestDamagedData();
    return Finish();
}
