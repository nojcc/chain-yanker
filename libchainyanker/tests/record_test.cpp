#include "chainyanker/record.h"

#include <csignal>

#include "test.h"

using namespace ChainYanker;

static const Function kFunctions[] = {{0x100, "First", "os", "port"}, {0x200, "Second", "video", nullptr}};

static void CallBoth() {
    const unsigned long long arguments[] = {7, 8, 9, 10, 11, 12, 13, 14, 15, 16, 17};
    SetFunctions(kFunctions, 2);
    RecordCall("Second", arguments, 11);
    RecordCall("Unknown", nullptr, 0);
    RecordCall("Second", arguments, 1);
}

static void TestTable() {
    CHECK(FindFunction("First") == nullptr);
    SetFunctions(kFunctions, 2);
    CHECK(FindFunction("Second") == &kFunctions[1] && FindFunction("Third") == nullptr);
}

static void TestCalls() {
    CallRecord record;
    CHECK(!GetCallRecord("Second", &record));
    CallBoth();
    CHECK(GetCallRecord("Second", &record));
    CHECK(record.count == 2 && record.argumentCount == 1 && record.arguments[0] == 7);
    CHECK(!GetCallRecord("First", &record));
}

static void TestSummary() {
    CallBoth();
    PrintCallRecords();
}

// It stops the program with SIGABRT.
static void Stopped(int) {
    std::_Exit(0);
}

static void TestStrict() {
    std::signal(SIGABRT, Stopped);
    const unsigned long long argument = 7;
    SetFunctions(kFunctions, 2);
    SetStrict(true);
    RecordCall("Second", &argument, 1);
    CHECK(false);
}

int main(int argc, char** argv) {
    const TestCase cases[] = {
        {"table", TestTable}, {"calls", TestCalls}, {"summary", TestSummary}, {"strict", TestStrict}};
    return RunCase(cases, argc, argv);
}
