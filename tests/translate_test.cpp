// Runs harbour.c and lighthouse.c after scripts/translate.py has rewritten them. The expected values are worked out by
// hand from their text.
#include "harbour.h"

#include <cstddef>
#include <cstring>

#include "translate/functions.h"
#include "ps2/translated.h"
#include "test.h"

using Ps2Host::AddressOf;
using Ps2Host::Pointer;

static_assert(sizeof(Boat) == 40 && offsetof(Boat, rule) == 8 && offsetof(Boat, cargo) == 24);
static_assert(sizeof(Buoy) == 12 && offsetof(Buoy, wave) == 6);

static constexpr unsigned kStack = 0x01E00000, kTexts = 0x01E80000, kFunction = 0xD0000000;

static unsigned lastFormat;

extern "C" {
int CountLetters(const char* text) {
    return static_cast<int>(std::strlen(text));
}

const char* FindLetter(const char* text, int letter) {
    return std::strchr(text, letter);
}

void Repeat(int (*step)(int), int times, int* sum) {
    for (int i = 0; i < times; i++) {
        *sum = step(*sum);
    }
}

int Note(const char* format, ...) {
    lastFormat = AddressOf(format);
    return CountLetters(format);
}

double Halve(double value) {
    return value / 2;
}

float AddOutside(float a, float b) {
    return a + b;
}

float CallBack(float (*add)(float, float), float a, float b) {
    return add(a, b) + b;
}

float AddLikeCaller(float a, float b) {
    return a + b;
}
}

static void Open() {
    CHECK(Ps2Host::OpenMemory() && Ps2_AddTranslatedCode());
    Ps2Host::SetStack(kStack, 0x1000);
}

// Copies a text to the PS2's memory.
static const char* Text(const char* text) {
    static unsigned end = kTexts;
    char* copy = static_cast<char*>(Ps2Host::PointerTo(end));
    std::strcpy(copy, text);
    end += static_cast<unsigned>(std::strlen(text)) + 1;
    return copy;
}

static void TestLists() {
    Open();
    CHECK(Harbour_Count() == 0 && !gFirst);
    CHECK(Harbour_Arrive(&gBoats[0]) == nullptr && Harbour_Arrive(&gBoats[2]) == &gBoats[0]);
    CHECK(Harbour_Count() == 2 && gFirst == &gBoats[2] && gLast == &gBoats[0] && gFirst->next == gLast);
    CHECK(*static_cast<unsigned*>(Ps2Host::PointerTo(0x01F00000)) == 0x01F00150); // where symbols.txt has gBoats[2]
}

static void TestArrays() {
    Open();
    int* numbers = static_cast<int*>(Ps2Host::PointerTo(kTexts));
    for (int i = 0; i < 8; i++) {
        numbers[i] = i + 1;
    }
    CHECK(Harbour_Walk(numbers) == 1331633547);
    for (int i = 0; i < 4; i++) {
        gBoats[i].length = static_cast<short>(10 + i);
    }
    CHECK(Harbour_SumLengths(gBoats, 4) == 46 && Harbour_SumLengths(&gBoats[2], 1) == 12);
    CHECK(Harbour_IsBetween(&gBoats[2], gBoats, gBoats + 4) == 2);
    CHECK(Harbour_IsBetween(&gBoats[3], gBoats, &gBoats[3]) == -1 && Harbour_IsBetween(nullptr, gBoats, gBoats) == -1);
}

static void TestVariables() {
    Open();
    CHECK(std::strcmp(Harbour_Kind(0), "ferry") == 0 && std::strcmp(Harbour_Kind(1), "tug") == 0);
    CHECK(Harbour_Kind(2) == Harbour_Kind(0) && std::strcmp(Harbour_Kind(3), "unknown") == 0);
    CHECK(Harbour_Kind(-1) == nullptr);
    CHECK(Harbour_Spell() == 5320);
    CHECK(Harbour_Ticket() == 100 && Harbour_Ticket() == 101);
    CHECK(Harbour_Visits == 3 && std::strcmp(Lighthouse_FirstName(), "north") == 0);
    CHECK(std::strcmp(Harbour_Names[1], "south") == 0 && std::strcmp(Harbour_Names[2], "west") == 0);
}

static int HostRule(Pointer<const Boat> boat, int value) {
    return boat->length * 2 + value;
}

static void TestFunctions() {
    Open();
    Boat& boat = gBoats[1];
    boat.length = 10;
    CHECK(Harbour_Judge(&boat, 9) == 105 && Harbour_Judge(&boat, 9) == 101); // it sets the rule the first time
    CHECK(boat.rule(&boat, 9) == 1 && boat.rule(&boat, 10) == 0);
    CHECK(Ps2Host::AddFunction(kFunction, reinterpret_cast<Ps2HostFunction>(HostRule)));
    boat.rule = {kFunction};
    CHECK(Harbour_Judge(&boat, 1) == 2341);

    CHECK(Harbour_JudgeAll(&boat, 9) == 11941 && Harbour_Visits == 4);
    CHECK(Harbour_Rule(1)(&boat, 9) == 19 && Harbour_Rule(3).address == Harbour_Rule(2).address);
    // Each file has its own Longer.
    CHECK(Lighthouse_KnowsRule(Harbour_Rule(3)) == 1 && Lighthouse_KnowsRule(Harbour_Rule(0)) == 3);
    CHECK(Lighthouse_KnowsRule(Harbour_Rule(1)) == 0);
}

static void TestLocals() {
    Open();
    CHECK(Harbour_Split(93) == 934973);
    CHECK(Harbour_Tower(1, nullptr) == 123);
    CHECK(Harbour_Overrun(1) == 1);
    CHECK(Ps2Host_EnterFrame(0x1000).address == kStack); // nothing is left there
}

#if defined(__has_feature)
#if __has_feature(address_sanitizer)
#define CHECKS_ADDRESSES
extern "C" void __asan_on_error() {
    std::_Exit(0);
}
#endif
#endif

// The build with AddressSanitizer notices a wrong index.
static void TestOverrun() {
    Open();
    Harbour_Overrun(2);
#ifdef CHECKS_ADDRESSES
    CHECK(false);
#endif
}

static void TestStructures() {
    Open();
    const Point middle = Harbour_Middle({1, 2}, {3, 6});
    CHECK(middle.x == 2 && middle.y == 4);
    const Ps2Host::Local<Point> point, by;
    *point = {1, 2};
    *by = {4, 6};
    CHECK(Harbour_Move(point.Get(), by.Get()) == 3 && point->x == 5 && point->y == 8);
}

static void TestSizes() {
    Open();
    const int sizes[] = {40, 24, 8, 11, 36, 53};
    for (int i = 0; i < 6; i++) {
        CHECK(Harbour_Sizes(i) == sizes[i]);
    }
}

static void TestArguments() {
    Open();
    const Ps2Host::Local<int> first, second;
    *first = 2;
    *second = 3;
    CHECK(Harbour_SumThree(first.Get(), 2.5f, 7) == 11);
    CHECK(Harbour_Tenth(1, 2, 3, 4, 5, 6, 7, 8, AddressOf(first.Get()), AddressOf(second.Get())) == 3236);
    CHECK(Lighthouse_FindBerth(0x10002, 0x1FF, 0x3FFFF) == 2254);
    CHECK(Lighthouse_Wind() == 3);
}

static void TestHost() {
    Open();
    CHECK(Harbour_AskHost(Text("taxi")) == 2218 && lastFormat != 0);
    CHECK(Harbour_AskHost(Text("boat")) == 2918);
}

static void TestNumbers() {
    Open();
    CHECK(Harbour_ReadRaw(&gBoats[3]) == 253 && gBoats[3].weight == 0x01020304);
}

static void TestMacros() {
    Open();
    const Ps2Host::Local<int> number;
    *number = 20;
    D_01F00010 = 5;
    gBoats[0].state.isAway = 1;
    CHECK(Harbour_Macros(&gBoats[0], number.Get()) == 212 && *number == 16);
    const Ps2Host::Local<Buoy> buoy;
    buoy->mark = Text("red");
    CHECK(std::strcmp(Buoy_Mark(buoy.Get()), "red") == 0);
    CHECK(gBoats[0].cargo == 1LL << 40 && std::strcmp(gBoats[0].name, "Seven!") == 0);
}

static unsigned Bits(float value) {
    unsigned bits;
    std::memcpy(&bits, &value, sizeof(bits));
    return bits;
}

static unsigned long long Bits(double value) {
    unsigned long long bits;
    std::memcpy(&bits, &value, sizeof(bits));
    return bits;
}

// Three quarters of the distance from 1 to the next number, which is 0x3F800001.
static constexpr float kPart = 0x3p-25f;

static void TestFloats() {
    Open();
    CHECK(Harbour_Fill(0.1f) == 11); // after 10 it's 0x3F7FFFFD
    CHECK(Bits(Harbour_Add(1, kPart)) == 0x3F800000 && Bits(Harbour_Add(-1, -kPart)) == 0xBF800000);
    CHECK(Harbour_Add(0x1p-126f, -0x3p-127f) == 0); // the result is too small for an ordinary exponent
    CHECK(Bits(Harbour_AddOnOneLine(1, kPart)) == 0x3F800000);
    CHECK(Bits(Harbour_Root(5)) == 0x400F1BBC);
    const unsigned constants[] = {0xBEAAAAAB, 0x3DCCCCCD, 0x3EAAAAAB, 0x3DCCCCCD, 0x3EAAAAAB, 0x3EAAAAAB};
    for (int i = 0; i < 6; i++) {
        CHECK(Bits(Harbour_Constant(i)) == constants[i]);
    }
}

static void TestDoubles() {
    Open();
    CHECK(Bits(Harbour_Scale(3)) == 0x3E99999A);
    CHECK(Bits(Harbour_ScaleDouble(3, 0)) == 0x3FD3333333333334);
    CHECK(Bits(Harbour_ScaleDouble(5, 1)) == 0x3FE5555555555556);
    CHECK(Bits(Harbour_ScaleDouble(1, 2)) == 0x3FF0000000000001);
    CHECK(Harbour_ScaleInt(3) == 7 && Harbour_ScaleInt(-3) == -7);
}

// Other code rounds to the nearest number, also between two parts of a function that doesn't.
static void TestCalls() {
    Open();
    CHECK(Bits(Harbour_AddOutside(1, kPart)) == 0x3F800001);
    CHECK(Bits(Harbour_AddInside(1, kPart)) == 0x3F800000);
    CHECK(Bits(Harbour_CallBack(1, kPart)) == 0x3F800001);
    CHECK(Bits(AddLikeCaller(1, kPart)) == 0x3F800001);
}

int main(int argc, char** argv) {
    const TestCase cases[] = {{"lists", TestLists},
                              {"arrays", TestArrays},
                              {"variables", TestVariables},
                              {"functions", TestFunctions},
                              {"locals", TestLocals},
                              {"overrun", TestOverrun},
                              {"structures", TestStructures},
                              {"sizes", TestSizes},
                              {"arguments", TestArguments},
                              {"host", TestHost},
                              {"numbers", TestNumbers},
                              {"macros", TestMacros},
                              {"floats", TestFloats},
                              {"doubles", TestDoubles},
                              {"calls", TestCalls}};
    return RunCase(cases, argc, argv);
}
