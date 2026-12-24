#include "bindings/stand_in.h"

#include <iterator>

#include "bindings/system.h"
#include "chainyanker/record.h"

static const ChainYanker::Function kFunctions[] = {
#include "function_table.inc"
};

void Ps2_InstallFunctions(void) {
    ChainYanker::SetFunctions(kFunctions, static_cast<int>(std::size(kFunctions)));
}

void Ps2_RecordCall(const char* name, const unsigned long long* arguments, int count) {
    ChainYanker::RecordCall(name, arguments, count);
}
