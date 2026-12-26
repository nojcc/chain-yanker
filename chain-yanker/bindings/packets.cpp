// The graphics library, for the port's own code. The game writes to the hardware for these.
#include "bindings/system.h"
#include "ps2host/graphics.h"
#include "ps2host/memory.h"

void Ps2_SendPackets(const void* first) {
    Ps2Host::SendChain(Ps2Host::kVif1, Ps2Host::AddressOf(first));
}

void Ps2_WriteRegister(int number, unsigned long long value) {
    Ps2Host::WriteRegister(number, value);
}

void Ps2_ShowDisplay(void) {
    Ps2Host::ShowDisplay();
}

void Ps2_ResetGraphics(void) {
    Ps2Host::ResetGraphics();
}
