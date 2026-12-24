#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>

#include <SDL3/SDL.h>
#include <SDL3/SDL_main.h>

#include "game/files.h"
#include "platform/game.h"
#include "platform/platform.h"

static int Usage(const char* program) {
    std::fprintf(stderr,
                 "Usage: %s [--game FOLDER] [--config FILE] [--headless] [--log-input] [--frames COUNT]\n"
                 "       %s --set-game FOLDER [--config FILE]\n"
                 "  --set-game FOLDER  save where your copy of the game is, then quit\n"
                 "  --game FOLDER      use this copy of the game instead of the saved one\n"
                 "  --config FILE      use this settings file\n"
                 "  --headless         run without a window or sound hardware\n"
                 "  --log-input        print what the keyboard and gamepads do\n"
                 "  --frames COUNT     quit after COUNT frames\n",
                 program, program);
    return 2;
}

static int Fail(const std::string& error, const char* program) {
    std::fprintf(stderr,
                 "%s\n\n"
                 "Chain Yanker needs the files from the disc of your own copy of God Hand. To set the folder\n"
                 "they're in, run:\n\n"
                 "  %s --set-game FOLDER\n",
                 error.c_str(), program);
    return 1;
}

int main(int argc, char** argv) {
    Platform::Options options;
    std::string game, newGame, config;
    long frames = 0;
    for (int i = 1; i < argc; i++) {
        if (std::strcmp(argv[i], "--headless") == 0) {
            options.headless = true;
        } else if (std::strcmp(argv[i], "--log-input") == 0) {
            options.logInput = true;
        } else if (std::strcmp(argv[i], "--game") == 0 && i + 1 < argc) {
            game = argv[++i];
        } else if (std::strcmp(argv[i], "--set-game") == 0 && i + 1 < argc) {
            newGame = argv[++i];
        } else if (std::strcmp(argv[i], "--config") == 0 && i + 1 < argc) {
            config = argv[++i];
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

    if (config.empty()) {
        config = Platform::DefaultConfigPath();
    }
    std::string error;
    if (!newGame.empty()) {
        if (!Platform::SaveGameFolder(newGame, config, &error)) {
            return Fail(error, argv[0]);
        }
        std::printf("Saved the game's folder in %s\n", config.c_str());
        return 0;
    }
    game = Platform::FindGameFolder(game, config, &error);
    if (game.empty() || !Platform::OpenGame(game, &error)) {
        return Fail(error, argv[0]);
    }

    const bool started = Platform::Start(options) && Game_StartFiles();
    if (started) {
        long frame = 0;
        while (Platform::Update()) {
            Game_UpdateFiles();
            if (++frame == frames) {
                SDL_Event quit = {};
                quit.type = SDL_EVENT_QUIT;
                SDL_PushEvent(&quit);
            }
            SDL_Delay(16);
        }
    }
    Platform::Stop();
    Platform::CloseGame();
    return started ? 0 : 1;
}
