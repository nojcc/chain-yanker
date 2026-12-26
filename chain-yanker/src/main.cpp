#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <utility>

#include <SDL3/SDL.h>
#include <SDL3/SDL_main.h>

#include "bindings/system.h"
#include "ps2host/audio.h"
#include "ps2host/input.h"
#include "ps2host/memory_card.h"
#include "ps2host/record.h"
#include "ps2host/video.h"
#include "copy/copy.h"
#include "game/game.h"
#include "platform/platform.h"
#include "ps2/translated.h"
#include "tools/room_tools.h"

static int Usage(const char* program) {
    std::fprintf(stderr,
                 "Usage: %s [--game PATH] [--config FILE] [--headless] [--log-input] [--frames COUNT]\n"
                 "       %*s [--renderer gpu|processor] [--resolution 1-4] [--aspect WIDTH:HEIGHT]\n"
                 "       %*s [--save-image FILE] [--movie 1-6] [--debug-text] [--fades]\n"
                 "       %*s [--room NUMBER] [--place NUMBER] [--free-camera] [--camera X,Y,Z,TURN,TILT]\n"
                 "       %*s [--list-calls] [--strict]\n"
                 "       %s --set-game PATH [--config FILE]\n"
                 "  --set-game PATH    save where your copy of the game is, an .iso file or a folder, then quit\n"
                 "  --game PATH        use this copy of the game instead of the saved one\n"
                 "  --config FILE      use this settings file\n"
                 "  --renderer NAME    draw with the graphics card (gpu) or the processor\n"
                 "  --resolution 1-4   draw in this many times the PS2's resolution\n"
                 "  --aspect W:H       the shape of the picture, from 4:3 to 4:1\n"
                 "  --headless         run without a window or sound hardware, and draw with the processor unless\n"
                 "                     --renderer gpu is there too\n"
                 "  --log-input        print what the keyboard and gamepads do\n"
                 "  --frames COUNT     quit after COUNT frames\n"
                 "  --save-image FILE  save what the window shows as a PNG file before quitting\n"
                 "  --movie 1-6        play this one of the game's movies at the start\n"
                 "  --room NUMBER      open this room in place of the title screen, such as 100. --frames counts\n"
                 "                     from there\n"
                 "  --place NUMBER     start at this one of the room's places, from 0\n"
                 "  --free-camera      fly the camera with the first pad\n"
                 "  --camera X,Y,Z,TURN,TILT\n"
                 "                     the same, from this place and with these angles in degrees\n"
                 "  --debug-text       show the text that the game prints for its developers\n"
                 "  --fades            fade a coloured screen to black and back, over and over\n"
                 "  --list-calls       print the functions that aren't in the port yet when the game calls them, and\n"
                 "                     the calls to PS2 functions that do nothing yet before quitting\n"
                 "  --strict           stop at the first of those calls\n",
                 program, static_cast<int>(std::strlen(program)), "", static_cast<int>(std::strlen(program)), "",
                 static_cast<int>(std::strlen(program)), "", static_cast<int>(std::strlen(program)), "", program);
    return 2;
}

static int Fail(const std::string& error, const char* program) {
    std::fprintf(stderr,
                 "%s\n\n"
                 "Chain Yanker needs the files from the disc of your own copy of God Hand: an .iso image, or a\n"
                 "folder with the files. To set where that is, run:\n\n"
                 "  %s --set-game PATH\n",
                 error.c_str(), program);
    return 1;
}

// How to draw. Each is a line in the settings file too.
struct VideoOptions {
    std::string renderer, resolution, aspect;
};

// Returns false, after setting error, if a setting isn't one that there is.
static bool SetVideo(VideoOptions options, const std::string& config, std::string* error) {
    const std::pair<const char*, std::string*> settings[] = {
        {"renderer", &options.renderer}, {"resolution", &options.resolution}, {"aspect", &options.aspect}};
    for (const auto& [name, value] : settings) {
        if (value->empty() && !Copy::FindSetting(name, config, value, error)) {
            return false;
        }
    }
    Ps2Host::VideoSettings video;
    if (!options.renderer.empty() && options.renderer != "gpu" && options.renderer != "processor") {
        *error = "The renderer has to be gpu or processor, not " + options.renderer + ".";
        return false;
    }
    video.usesGraphicsCard = options.renderer != "processor";
    char rest;
    if ((!options.resolution.empty() &&
         std::sscanf(options.resolution.c_str(), "%d%c", &video.resolution, &rest) != 1) ||
        video.resolution < 1 || video.resolution > 4) {
        *error = "The resolution has to be from 1 to 4, not " + options.resolution + ".";
        return false;
    }
    if ((!options.aspect.empty() &&
         std::sscanf(options.aspect.c_str(), "%d:%d%c", &video.aspectWidth, &video.aspectHeight, &rest) != 2) ||
        !Ps2Host::SetVideo(video)) {
        *error = "The aspect has to be from 4:3 to 4:1, such as 16:9, not " + options.aspect + ".";
        return false;
    }
    return true;
}

int main(int argc, char** argv) {
    bool isHeadless = false, listCalls = false, showsDebugText = false, repeatsFades = false;
    int movie = 1, place = 0;
    long room = -1;
    bool isFlying = false, isPlaced = false;
    float view[5] = {};
    std::string game, newGame, config, image;
    VideoOptions video;
    long frames = 0;
    for (int i = 1; i < argc; i++) {
        if (std::strcmp(argv[i], "--headless") == 0) {
            isHeadless = true;
        } else if (std::strcmp(argv[i], "--log-input") == 0) {
            Ps2Host::LogInput(true);
        } else if (std::strcmp(argv[i], "--debug-text") == 0) {
            showsDebugText = true;
        } else if (std::strcmp(argv[i], "--fades") == 0) {
            repeatsFades = true;
        } else if (std::strcmp(argv[i], "--list-calls") == 0) {
            listCalls = true;
            SDL_SetLogPriority(SDL_LOG_CATEGORY_APPLICATION, SDL_LOG_PRIORITY_DEBUG); // Ps2_LogLeftOut
        } else if (std::strcmp(argv[i], "--strict") == 0) {
            Ps2Host::SetStrict(true);
        } else if (std::strcmp(argv[i], "--save-image") == 0 && i + 1 < argc) {
            image = argv[++i];
        } else if (std::strcmp(argv[i], "--renderer") == 0 && i + 1 < argc) {
            video.renderer = argv[++i];
        } else if (std::strcmp(argv[i], "--resolution") == 0 && i + 1 < argc) {
            video.resolution = argv[++i];
        } else if (std::strcmp(argv[i], "--aspect") == 0 && i + 1 < argc) {
            video.aspect = argv[++i];
        } else if (std::strcmp(argv[i], "--game") == 0 && i + 1 < argc) {
            game = argv[++i];
        } else if (std::strcmp(argv[i], "--set-game") == 0 && i + 1 < argc) {
            newGame = argv[++i];
        } else if (std::strcmp(argv[i], "--config") == 0 && i + 1 < argc) {
            config = argv[++i];
        } else if (std::strcmp(argv[i], "--movie") == 0 && i + 1 < argc) {
            const std::string number = argv[++i];
            if (number.size() != 1 || number[0] < '1' || number[0] > '0' + GAME_MOVIE_COUNT) {
                return Usage(argv[0]);
            }
            movie = number[0] - '0';
        } else if (std::strcmp(argv[i], "--room") == 0 && i + 1 < argc) {
            // As in the names of the rooms' files, which are hexadecimal
            char* end;
            room = std::strtol(argv[++i], &end, 16);
            if (*end != '\0' || end == argv[i] || room < 0 || room >= 0xFFFF) {
                return Usage(argv[0]);
            }
        } else if (std::strcmp(argv[i], "--place") == 0 && i + 1 < argc) {
            char rest;
            if (std::sscanf(argv[++i], "%d%c", &place, &rest) != 1 || place < 0 || place > 0xFF) {
                return Usage(argv[0]);
            }
        } else if (std::strcmp(argv[i], "--free-camera") == 0) {
            isFlying = true;
        } else if (std::strcmp(argv[i], "--camera") == 0 && i + 1 < argc) {
            char rest;
            if (std::sscanf(argv[++i], "%f,%f,%f,%f,%f%c", &view[0], &view[1], &view[2], &view[3], &view[4], &rest) !=
                5) {
                return Usage(argv[0]);
            }
            isPlaced = true;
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
    if (isHeadless) {
        Ps2Host::RunHeadless(video.renderer == "gpu");
    }
    std::string error;
    if (!newGame.empty()) {
        if (!Copy::SaveGamePath(newGame, config, &error)) {
            return Fail(error, argv[0]);
        }
        std::printf("Saved the path of your copy of the game in %s\n", config.c_str());
        return 0;
    }
    if (!SetVideo(video, config, &error)) {
        std::fprintf(stderr, "%s\n", error.c_str());
        return 1;
    }
    game = Copy::FindGamePath(game, config, &error);
    if (game.empty() || !Copy::OpenGame(game, &error)) {
        return Fail(error, argv[0]);
    }

    if (!Ps2_Start() || !Ps2_AddTranslatedCode()) {
        return 1;
    }
    Game_ChooseMovie(movie);
    Game_ShowDebugText(showsDebugText);
    Game_RepeatFades(repeatsFades);
    if (room >= 0) {
        RoomTools_OpenRoom(static_cast<int>(room), place);
    }
    if (isFlying) {
        RoomTools_UseFreeCamera();
    }
    if (isPlaced) {
        RoomTools_PlaceCamera(view[0], view[1], view[2], view[3], view[4]);
    }
    // Next to the settings, so that each settings file has its own saves.
    const std::string cards = config.substr(0, config.find_last_of("/\\") + 1) + "memory-cards";
    Ps2Host::SetMemoryCardFolder(cards.c_str());
    bool worked = Ps2Host::OpenWindow("Chain Yanker");
    if (worked) {
        // The program runs without these too.
        Ps2Host::OpenInput();
        Ps2Host::OpenSound();
        worked = Game_Start();
    }
    if (worked) {
        for (long frame = 0; Ps2Host::UpdateWindow() && (frames == 0 || frame < frames);) {
            frame += RoomTools_Step();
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
