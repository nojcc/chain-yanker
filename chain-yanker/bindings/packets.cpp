// The graphics library, for the port's own code. The game writes to the hardware for these.
#include <SDL3/SDL_log.h>

#include "bindings/system.h"
#include "ps2host/graphics.h"

void Ps2_AddMemory(void* start, unsigned int size) {
    if (!Ps2Host::AddMemory(start, size)) {
        SDL_LogError(SDL_LOG_CATEGORY_APPLICATION, "There's no address for a part of the game's memory");
    }
}

unsigned int Ps2_Address(const void* pointer) {
    return Ps2Host::GetAddress(pointer);
}

void* Ps2_Pointer(unsigned int address) {
    return Ps2Host::GetPointer(address);
}

void Ps2_SendPackets(const void* first) {
    Ps2Host::SendChain(Ps2Host::GetAddress(first));
}

void Ps2_WriteRegister(int number, unsigned long long value) {
    Ps2Host::WriteRegister(number, value);
}

void Ps2_ShowFrame(int address, int bufferWidth, int width, int height) {
    Ps2Host::ShowFrame(address, bufferWidth, width, height);
}

void Ps2_ResetGraphics(void) {
    Ps2Host::ResetGraphics();
}
