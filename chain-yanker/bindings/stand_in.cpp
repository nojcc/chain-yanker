#include "bindings/stand_in.h"

#include <iterator>

#include "bindings/system.h"
#include "ps2host/record.h"

static const Ps2Host::Function kFunctions[] = {
#include "function_table.inc"
};

void Ps2_InstallFunctions(void) {
    Ps2Host::SetFunctions(kFunctions, static_cast<int>(std::size(kFunctions)));
}

void Ps2_RecordCall(const char* name, const unsigned long long* arguments, int count) {
    Ps2Host::RecordCall(name, arguments, count);
}
