#include "ps2host/rounding.h"

#include <cmath>
#include <cstring>
#include <thread>

#include "test.h"

using Ps2Host::ConsoleRounding;
using Ps2Host::HostRounding;

// The compiler can't work out anything with these before the program runs, or in another order.
static volatile float a, b, result;

static unsigned Bits(float value) {
    unsigned bits;
    std::memcpy(&bits, &value, sizeof(bits));
    return bits;
}

static float FromBits(unsigned bits) {
    float value;
    std::memcpy(&value, &bits, sizeof(value));
    return value;
}

static unsigned Add(float first, float second) {
    a = first;
    b = second;
    result = a + b;
    return Bits(result);
}

static unsigned Multiply(float first, float second) {
    a = first;
    b = second;
    result = a * b;
    return Bits(result);
}

static unsigned Divide(float first, float second) {
    a = first;
    b = second;
    result = a / b;
    return Bits(result);
}

static unsigned Root(float value) {
    a = value;
    result = std::sqrt(a);
    return Bits(result);
}

static unsigned Convert(int value) {
    volatile int number = value;
    result = static_cast<float>(number);
    return Bits(result);
}

// 3 * 2^-25, which is three quarters of the distance from 1 to the next number.
static constexpr float kPart = 0x3p-25f;

static bool IsConsole() {
    return Add(1, kPart) == 0x3F800000;
}

static bool IsHost() {
    return Add(1, kPart) == 0x3F800001;
}

static void TestHost() {
    CHECK(IsHost() && Add(-1, -kPart) == 0xBF800001);
    CHECK(Divide(1, 3) == 0x3EAAAAAB && Divide(-2, 3) == 0xBF2AAAAB);
    CHECK(Root(5) == 0x400F1BBD);
    CHECK(Convert(0x2000003) == 0x4C000001); // the nearest multiple of 4
}

static void TestConsole() {
    const ConsoleRounding rounding;
    CHECK(IsConsole() && Add(-1, -kPart) == 0xBF800000);
    CHECK(Divide(1, 3) == 0x3EAAAAAA && Divide(-2, 3) == 0xBF2AAAAA);
    CHECK(Root(5) == 0x400F1BBC);
    CHECK(Convert(0x2000003) == 0x4C000000 && Convert(-0x2000003) == 0xCC000000);

    // Adding 0.1 ten times doesn't reach 1.
    float sum = 0;
    for (int i = 0; i < 10; i++) {
        sum = FromBits(Add(sum, 0.1f));
    }
    CHECK(Bits(sum) == 0x3F7FFFFD);
}

static void TestSmall() {
    const float smallest = FromBits(0x00800000), half = FromBits(0x00400000);
    CHECK(Multiply(smallest, 0.5f) == 0x00400000 && Multiply(half, 4) == 0x01000000);
    const ConsoleRounding rounding;
    CHECK(Multiply(smallest, 0.5f) == 0 && Multiply(half, 4) == 0);
    CHECK(Multiply(smallest, 2) == 0x01000000);
    a = half;
    b = 0;
    CHECK(a == b);
}

static void TestScopes() {
    {
        const ConsoleRounding outer;
        CHECK(IsConsole());
        {
            const HostRounding host;
            CHECK(IsHost());
            {
                const ConsoleRounding inner;
                CHECK(IsConsole());
            }
            CHECK(IsHost());
        }
        CHECK(IsConsole());
        {
            const ConsoleRounding same;
            CHECK(IsConsole());
        }
        CHECK(IsConsole());
    }
    CHECK(IsHost());
    const Ps2HostRounding before = Ps2Host_UseConsoleRounding();
    CHECK(IsConsole());
    Ps2Host_RestoreRounding(&before);
    CHECK(IsHost());
}

static void TestThreads() {
    bool isConsole = false;
    std::thread([&] {
        const ConsoleRounding rounding;
        isConsole = IsConsole();
    }).join();
    CHECK(isConsole && IsHost());
}

int main(int argc, char** argv) {
    const TestCase cases[] = {{"host", TestHost},
                              {"console", TestConsole},
                              {"small", TestSmall},
                              {"scopes", TestScopes},
                              {"threads", TestThreads}};
    return RunCase(cases, argc, argv);
}
