#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>

#include <SDL3/SDL.h>
#include <SDL3/SDL_main.h>

#include "bindings/system.h"
#include "ps2host/audio.h"
#include "ps2host/input.h"
#include "ps2host/record.h"
#include "ps2host/video.h"
#include "copy/copy.h"
#include "game/game.h"
#include "platform/platform.h"

static int Usage(const char* program) {
    std::fprintf(stderr,
                 "Usage: %s [--game FOLDER] [--config FILE] [--headless] [--log-input] [--frames COUNT]\n"
                 "       %*s [--save-image FILE] [--debug-text] [--fades]\n"
                 "       %*s [--list-calls] [--strict]\n"
                 "       %s --set-game FOLDER [--config FILE]\n"
                 "  --set-game FOLDER  save where your copy of the game is, then quit\n"
                 "  --game FOLDER      use this copy of the game instead of the saved one\n"
                 "  --config FILE      use this settings file\n"
                 "  --headless         run without a window or sound hardware\n"
                 "  --log-input        print what the keyboard and gamepads do\n"
                 "  --frames COUNT     quit after COUNT frames\n"
                 "  --save-image FILE  save what the window shows as a PNG file before quitting\n"
                 "  --debug-text       show the text that the game prints for its developers\n"
                 "  --fades            fade a coloured screen to black and back, over and over\n"
                 "  --list-calls       print the calls to PS2 functions that do nothing yet before quitting\n"
                 "  --strict           stop at the first of those calls\n",
                 program, static_cast<int>(std::strlen(program)), "", static_cast<int>(std::strlen(program)), "",
                 program);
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
    bool listCalls = false;
    std::string game, newGame, config, image;
    long frames = 0;
    for (int i = 1; i < argc; i++) {
        if (std::strcmp(argv[i], "--headless") == 0) {
            Ps2Host::RunHeadless();
        } else if (std::strcmp(argv[i], "--log-input") == 0) {
            Ps2Host::LogInput(true);
        } else if (std::strcmp(argv[i], "--debug-text") == 0) {
            Game_ShowDebugText(true);
        } else if (std::strcmp(argv[i], "--fades") == 0) {
            Game_RepeatFades(true);
        } else if (std::strcmp(argv[i], "--list-calls") == 0) {
            listCalls = true;
        } else if (std::strcmp(argv[i], "--strict") == 0) {
            Ps2Host::SetStrict(true);
        } else if (std::strcmp(argv[i], "--save-image") == 0 && i + 1 < argc) {
            image = argv[++i];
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
        config = Copy::DefaultConfigPath();
    }
    std::string error;
    if (!newGame.empty()) {
        if (!Copy::SaveGameFolder(newGame, config, &error)) {
            return Fail(error, argv[0]);
        }
        std::printf("Saved the game's folder in %s\n", config.c_str());
        return 0;
    }
    game = Copy::FindGameFolder(game, config, &error);
    if (game.empty() || !Copy::OpenGame(game, &error)) {
        return Fail(error, argv[0]);
    }

    Ps2_InstallFunctions();
    bool worked = Ps2Host::OpenWindow("Chain Yanker");
    if (worked) {
        // The program runs without these too.
        Ps2Host::OpenInput();
        Ps2Host::OpenSound();
        worked = Game_Start();
    }
    if (worked) {
        for (long frame = 1; Ps2Host::UpdateWindow() && (frames == 0 || frame <= frames); frame++) {
            Game_RunFrame();
        }
        worked = image.empty() || Ps2Host::SaveWindowImage(image.c_str());
    }
    Game_Stop();
    if (listCalls) {
        Ps2Host::PrintCallRecords();
    }
    Ps2Host::CloseSound();
    Ps2Host::CloseInput();
    Ps2Host::CloseWindow();
    Copy::CloseGame();
    return worked ? 0 : 1;
}
