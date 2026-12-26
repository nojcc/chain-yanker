#include "ps2host/memory.h"

#include <csignal>

#include "ps2host/os.h"
#include "ps2host/record.h"
#include "test.h"

#if defined(__has_feature)
#if __has_feature(address_sanitizer)
#define CHECKS_ADDRESSES
#include <sanitizer/asan_interface.h>
#endif
#endif

using namespace Ps2Host;

static constexpr unsigned kMain = 0x200000;   // in main memory
static constexpr unsigned kExtra = 0x8000000; // not on the console

static unsigned& Word(unsigned address) {
    return *static_cast<unsigned*>(PointerTo(address));
}

static void TestParts() {
    CHECK(OpenMemory() && OpenMemory());
    CHECK(HasMemory(kMain, 16) && Word(kMain) == 0);
    CHECK(HasMemory(32 << 20, 0) && !HasMemory(32 << 20, 1) && !HasMemory((32 << 20) - 4, 8));
    CHECK(!HasMemory(0, 4) && !HasMemory((1 << 20) - 1, 1) && HasMemory(1 << 20, 1));
    CHECK(HasMemory(0x70000000, 0x4000) && !HasMemory(0x70000000, 0x4001));

    CHECK(!HasMemory(kExtra, 1));
    CHECK(AddMemory(kExtra + 0x100, 0x20000));
    CHECK(HasMemory(kExtra + 0x100, 0x20000) && !HasMemory(kExtra, 4));
    CHECK(Word(kExtra + 0x100) == 0);
    Word(kExtra + 0x20000) = 5;
    CHECK(AddMemory(kExtra + 0x100, 0x20000) && Word(kExtra + 0x20000) == 5);
    CHECK(!AddMemory(kExtra, 0) && !AddMemory(0xFFFFFF00, 0x200));
    CHECK(AddMemory(0xFFFFFF00, 0x100));
}

static void TestMirrors() {
    CHECK(OpenMemory());
    Word(kMain) = 1;
    CHECK(Word(0x20000000 | kMain) == 1 && Word(0x30000000 | kMain) == 1);
    Word(0x20000000 | (kMain + 4)) = 2;
    CHECK(Word(kMain + 4) == 2);
    CHECK(HasMemory(0x20000000 | kMain, 4) && !HasMemory(0x20000000, 4) && !HasMemory(0x10000000 | kMain, 4));
}

static void TestMoreMain() {
    CHECK(!OpenMemory(1 << 20) && !OpenMemory(257 << 20) && !OpenMemory((32 << 20) + 1));
    CHECK(OpenMemory(64 << 20));
    CHECK(HasMemory((64 << 20) - 4, 4) && !HasMemory(64 << 20, 1));
    Word(0x3000000) = 1;
    CHECK(Word(0x23000000) == 1 && Word(0x33000000) == 1);
}

static void Pass(int) {
    std::_Exit(0);
}

static void TestWild() {
    CHECK(OpenMemory());
    std::signal(SIGSEGV, Pass);
    std::signal(SIGBUS, Pass);
    *static_cast<volatile unsigned*>(static_cast<void*>(&Word(4))) = 1;
    CHECK(false);
}

struct Node {
    Pointer<Node> next;
    Pointer<const char> name;
    int value;
};

static int Sum(Pointer<const Node> first) {
    int sum = 0;
    for (const Node* node = first; node != nullptr; node = node->next) {
        sum += node->value;
    }
    return sum;
}

static void TestPointers() {
    CHECK(OpenMemory());
    CHECK(sizeof(Node) == 12);
    CHECK(AddressOf(nullptr) == 0 && PointerTo(0) == nullptr);
    CHECK(AddressOf(PointerTo(kMain)) == kMain && AddressOf(PointerTo(0xFFFFFFFF)) == 0xFFFFFFFF);
    Node* nodes = static_cast<Node*>(PointerTo(kMain));
    char* name = static_cast<char*>(PointerTo(kMain + 0x100));
    std::strcpy(name, "two");
    nodes[0] = {&nodes[1], nullptr, 1};
    nodes[1] = {nullptr, name, 2};
    CHECK(Word(kMain) == kMain + 12 && Word(kMain + 4) == 0 && Word(kMain + 16) == kMain + 0x100);
    Pointer<Node> first = nodes;
    CHECK(first->next->value == 2 && first[1].value == 2 && (first + 1)->value == 2 && (*first).value == 1);
    CHECK(first == nodes && first->next != nullptr && !first->name && nodes[1].name[1] == 'w');
    CHECK(Sum(first) == 3 && Sum(nodes) == 3 && Sum(nullptr) == 0);
    const Address<Node> result = {kMain}; // as a function in C returns it
    const Pointer<const Node> constant = result;
    CHECK(sizeof(result) == 4 && result == nodes && result->value == 1 && constant == nodes && Sum(result) == 3);
}

static void TestOutside() {
    CHECK(OpenMemory());
    std::signal(SIGABRT, Pass);
    int onTheHost = 0;
    AddressOf(&onTheHost);
    CHECK(false);
}

static int Twice(int value) {
    return value * 2;
}

static int Thrice(int value) {
    return value * 3;
}

static void TestFunctions() {
    const auto twice = reinterpret_cast<Ps2HostFunction>(Twice), thrice = reinterpret_cast<Ps2HostFunction>(Thrice);
    CHECK(AddFunction(kMain, twice) && AddFunction(kMain + 4, thrice) && AddFunction(0xFFFFFFFC, thrice));
    CHECK(AddFunction(kMain, twice) && !AddFunction(kMain, thrice) && !AddFunction(kMain + 9, thrice));
    CHECK(Ps2Host_GetFunction(kMain) == twice && Ps2Host_GetFunction(kMain + 4) == thrice);
    const Pointer<int(int)> none = {0}, pointer = {0xFFFFFFFC};
    CHECK(!none && pointer && pointer(5) == 15);
}

static void TestMissing() {
    CHECK(AddFunction(kMain, reinterpret_cast<Ps2HostFunction>(Twice)));
    const Pointer<int(int)> before = {kMain - 4}, within = {kMain + 1}, elsewhere = {0x10};
    CHECK(before(5) == 0 && within(5) == 0 && elsewhere(5) == 0 && elsewhere(6) == 0);
    CallRecord record;
    CHECK(GetCallRecord("0x00000010", &record) && record.count == 2);
    CHECK(GetCallRecord("0x00200001", &record) && record.count == 1);
    CHECK(!GetCallRecord("0x00200000", &record));
}

static void TestFrames() {
    CHECK(OpenMemory());
    SetStack(kMain + 4, 0x105); // its ends aren't multiples of 16
    const Ps2HostFrame first = Ps2Host_EnterFrame(1), second = Ps2Host_EnterFrame(0x20);
    CHECK(first.address == kMain + 0xF0 && second.address == kMain + 0xD0);
    Ps2Host_LeaveFrame(&second);
    {
        const Local<int[3]> numbers;
        CHECK(AddressOf(&*numbers) == kMain + 0xE0 && (*numbers)[2] == 0);
        (*numbers)[2] = 7;
    }
    const Local<Node> node; // where the numbers were
    CHECK(AddressOf(node.Get()) == kMain + 0xE0 && node->value == 0);
    CHECK(Ps2Host_EnterFrame(0xD0).address == kMain + 0x10); // all that's left
}

static void TestFull() {
    CHECK(OpenMemory());
    std::signal(SIGABRT, Pass);
    SetStack(kMain, 0x100);
    Ps2Host_EnterFrame(0xF1);
    Ps2Host_EnterFrame(1);
    CHECK(false);
}

// A thread that is stopped never leaves its frames. The next one gets the same stack.
static void TestReused() {
    CHECK(OpenMemory());
    SetStack(kMain, 0x100);
    const Ps2HostFrame frame = Ps2Host_EnterFrame(0x20);
#ifdef CHECKS_ADDRESSES
    __asan_poison_memory_region(PointerTo(frame.address), 0x20);
#endif
    CHECK(frame.address == kMain + 0xE0);
    SetStack(kMain, 0x100);
    std::memset(PointerTo(kMain), 1, 0x100);
    CHECK(Ps2Host_EnterFrame(0x100).address == kMain);
}

static void Fill(void* number) {
    const unsigned value = *static_cast<int*>(number);
    SetStack(kMain + value * 0x1000, 0x1000);
    const Local<unsigned> local;
    *local = value;
    SleepThread(); // lets the other one fill its own
    CHECK(*local == value && AddressOf(local.Get()) == kMain + value * 0x1000 + 0xFF0);
    *static_cast<int*>(number) = -1;
}

static void TestThreads() {
    CHECK(OpenMemory());
    int numbers[] = {1, 2}, threads[2];
    for (int i = 0; i < 2; i++) {
        threads[i] = NewThread(Fill, 0); // runs at once
        CHECK(StartThread(threads[i], &numbers[i]) && numbers[i] == i + 1);
    }
    for (int i = 0; i < 2; i++) {
        CHECK(WakeThread(threads[i]) && numbers[i] == -1);
    }
    StopThreads();
}

int main(int argc, char** argv) {
    const TestCase cases[] = {{"parts", TestParts},         {"mirrors", TestMirrors},   {"more-main", TestMoreMain},
                              {"wild", TestWild},           {"pointers", TestPointers}, {"outside", TestOutside},
                              {"functions", TestFunctions}, {"missing", TestMissing},   {"frames", TestFrames},
                              {"full", TestFull},           {"reused", TestReused},     {"threads", TestThreads}};
    return RunCase(cases, argc, argv);
}
