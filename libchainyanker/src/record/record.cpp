#include "chainyanker/record.h"

#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <map>
#include <mutex>
#include <string>
#include <utility>
#include <vector>

namespace ChainYanker {
namespace {

std::mutex mutex;
const Function* table;
int tableCount;
std::map<std::string, CallRecord> records;
bool isStrict;

const Function* Find(const char* name) {
    const Function* end = table + tableCount;
    const Function* found = std::find_if(table, end, [name](const Function& f) { return !std::strcmp(f.name, name); });
    return found == end ? nullptr : found;
}

void Print(const std::string& name, const CallRecord& record) {
    const Function* function = Find(name.c_str());
    std::fprintf(stderr, "%8llu  0x%08X  %-11s %s (", record.count, function ? function->address : 0,
                 function ? function->piece : "", name.c_str());
    for (int i = 0; i < std::min(record.argumentCount, kMaxRecordedArguments); i++) {
        std::fprintf(stderr, "%s0x%llX", i ? ", " : "", record.arguments[i]);
    }
    std::fprintf(stderr, "%s)\n", record.argumentCount > kMaxRecordedArguments ? ", ..." : "");
}

} // namespace

void SetFunctions(const Function* functions, int count) {
    std::lock_guard lock(mutex);
    table = functions;
    tableCount = count;
}

const Function* FindFunction(const char* name) {
    std::lock_guard lock(mutex);
    return Find(name);
}

void RecordCall(const char* name, const unsigned long long* arguments, int argumentCount) {
    std::lock_guard lock(mutex);
    CallRecord& record = records[name];
    record.count++;
    record.argumentCount = argumentCount;
    std::copy_n(arguments, std::min(argumentCount, kMaxRecordedArguments), record.arguments);
    if (isStrict) {
        std::fprintf(stderr, "This function only has a stand-in:\n");
        Print(name, record);
        std::abort();
    }
}

bool GetCallRecord(const char* name, CallRecord* record) {
    std::lock_guard lock(mutex);
    const auto found = records.find(name);
    if (found == records.end()) {
        return false;
    }
    *record = found->second;
    return true;
}

void SetStrict(bool strict) {
    std::lock_guard lock(mutex);
    isStrict = strict;
}

void PrintCallRecords() {
    std::lock_guard lock(mutex);
    std::vector<std::pair<std::string, CallRecord>> sorted(records.begin(), records.end());
    std::stable_sort(sorted.begin(), sorted.end(),
                     [](const auto& a, const auto& b) { return a.second.count > b.second.count; });
    std::fprintf(stderr, "Calls to functions that only have a stand-in, with the arguments of the last one:\n");
    for (const auto& [name, record] : sorted) {
        Print(name, record);
    }
}

} // namespace ChainYanker
