#include <cstdio>

#include "platform.h"

int main() {
    std::printf("Chain Yanker %s for %s\n", CHAIN_YANKER_VERSION, Platform::Name());
    return 0;
}
