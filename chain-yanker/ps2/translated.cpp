#include "ps2/translated.h"

#include <cstring>

#include <SDL3/SDL_log.h>

using Ps2Host::HostRounding;

double Ps2_AddDoubles(double a, double b) {
    const HostRounding rounding;
    return a + b;
}

double Ps2_SubtractDoubles(double a, double b) {
    const HostRounding rounding;
    return a - b;
}

double Ps2_MultiplyDoubles(double a, double b) {
    const HostRounding rounding;
    return a * b;
}

double Ps2_DivideDoubles(double a, double b) {
    const HostRounding rounding;
    return a / b;
}

float Ps2_DoubleToFloat(double value) {
    const HostRounding rounding;
    return static_cast<float>(value);
}

int Ps2_AddTranslatedFiles(const Ps2TranslatedFile* const* files, int count) {
    for (const Ps2TranslatedFile* const* place = files; place != files + count; place++) {
        const Ps2TranslatedFile& file = **place;
        if (file.size != 0 && !Ps2Host::AddMemory(file.address, file.size)) {
            return 0;
        }
        if (file.valuesSize != 0) {
            std::memcpy(Ps2Host::PointerTo(file.address), file.values, file.valuesSize);
        }
        for (u32 i = 0; i < file.functionCount; i++) {
            if (!Ps2Host::AddFunction(file.functions[i].address, file.functions[i].function)) {
                SDL_LogError(SDL_LOG_CATEGORY_APPLICATION, "Two functions have the address 0x%08X",
                             file.functions[i].address);
                return 0;
            }
        }
    }
    return 1;
}
