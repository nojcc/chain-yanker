#include "bindings/stand_in.h"

#include <vector>

#include "ps2host/memory.h"
#include "ps2host/record.h"

// A pointer into the PS2's memory is recorded as the address there.
void Ps2_RecordCall(const char* name, const unsigned long long* arguments, int count) {
    std::vector<unsigned long long> values(arguments, arguments + count);
    for (unsigned long long& value : values) {
        if (value >= PS2HOST_MEMORY && value - PS2HOST_MEMORY <= 0xFFFFFFFF) {
            value -= PS2HOST_MEMORY;
        }
    }
    Ps2Host::RecordCall(name, values.data(), count);
}
