// The console functions a program calls, and a record of the calls to those that only have a stand-in.
#ifndef CHAINYANKER_RECORD_H
#define CHAINYANKER_RECORD_H

namespace ChainYanker {

struct Function {
    unsigned int address; // in the program's executable on the console
    const char* name;     // the name that the program's code links to
    const char* piece;    // the console library it belongs to
    const char* provider; // what does its work, or null if it only has a stand-in
};

const int kMaxRecordedArguments = 10;

struct CallRecord {
    unsigned long long count;
    int argumentCount; // of the last call
    unsigned long long arguments[kMaxRecordedArguments];
};

// Gives the library the functions that the program calls. The table isn't copied.
void SetFunctions(const Function* functions, int count);

// The function with that name, or null if the table doesn't have it.
const Function* FindFunction(const char* name);

// Records a call to a stand-in.
void RecordCall(const char* name, const unsigned long long* arguments, int argumentCount);

// The calls recorded under a name. Returns false if there were none.
bool GetCallRecord(const char* name, CallRecord* record);

// In strict mode, the first call to a stand-in prints itself and aborts the program.
void SetStrict(bool strict);

// Prints every stand-in that was called to the error output, the most called first.
void PrintCallRecords();

} // namespace ChainYanker

#endif
