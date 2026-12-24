#include <cstdio>
#include <cstdlib>
#include <cstring>

#include <SDL3/SDL.h>
#include <SDL3/SDL_main.h>

#include "platform/platform.h"

static int Usage(const char* program) {
    std::fprintf(stderr,
                 "Usage: %s [--headless] [--log-input] [--frames COUNT]\n"
                 "  --headless      run without a window or sound hardware\n"
                 "  --log-input     print what the keyboard and gamepads do\n"
                 "  --frames COUNT  quit after COUNT frames\n",
                 program);
    return 2;
}

int main(int argc, char** argv) {
    Platform::Options options;
    long frames = 0;
    for (int i = 1; i < argc; i++) {
        if (std::strcmp(argv[i], "--headless") == 0) {
            options.headless = true;
        } else if (std::strcmp(argv[i], "--log-input") == 0) {
            options.logInput = true;
        } else if (std::strcmp(argv[i], "--frames") == 0 && i + 1 < argc) {
            char* end;
            frames = std::strtol(argv[++i], &end, 10);
            if (*end != '\0' || frames <= 0) {
                return Usage(argv[0]);
            }
        } else {
            return Usage(argv[0]);
        }
    }

    std::printf("Chain Yanker %s for %s\n", CHAIN_YANKER_VERSION, Platform::Name());
    std::fflush(stdout);

    const bool started = Platform::Start(options);
    if (started) {
        long frame = 0;
        while (Platform::Update()) {
            if (++frame == frames) {
                SDL_Event quit = {};
                quit.type = SDL_EVENT_QUIT;
                SDL_PushEvent(&quit);
            }
            SDL_Delay(16);
        }
    }
    Platform::Stop();
    return started ? 0 : 1;
}
