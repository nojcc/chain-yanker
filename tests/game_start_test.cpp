// Starts a made-up game with the game's own main function, and closes the window after a few frames of its main loop.
#include <cstdlib>
#include <cstdint>
#include <string>
#include <utility>
#include <vector>

#include <SDL3/SDL.h>
#include <SDL3/SDL_main.h>

#include "bindings/pictures.h"
#include "bindings/system.h"
#include "copy/copy.h"
#include "game/game.h"
#include "game_memory.h"
#include "made_up_game.h"
#include "ps2host/time.h"
#include "ps2host/video.h"

extern "C" {
#include "godhand/gameWork.h"
}

struct Picture {
    unsigned int blanks; // that there have been
    int frame;
};
static std::vector<Picture> sPictures;

static void End() {
    // The startup shows the first one.
    CHECK(sPictures.size() == 4);
    for (size_t i = 2; i < sPictures.size(); i++) {
        const Picture &last = sPictures[i - 1], &next = sPictures[i];
        CHECK(next.frame == last.frame + 1);
        // A frame takes as many vertical blanks as the game asks for, and not one more.
        CHECK(next.blanks - last.blanks == D_007474A0.unk569);
    }
    Game_Stop();
    Ps2Host::CloseWindow();
    Copy::CloseGame();
    std::exit(Finish()); // the main loop never returns
}

static void OnPicture() {
    sPictures.push_back({static_cast<unsigned int>(Ps2_VblankCount()), static_cast<int>(D_007474A0.frame)});
    if (sPictures.size() == 4) {
        SDL_Event quit = {};
        quit.type = SDL_EVENT_QUIT;
        SDL_PushEvent(&quit);
    }
    if (!Ps2Host::UpdateWindow()) {
        Draw_OnPicture(nullptr);
        End();
    }
}

int main(int, char**) {
    Ps2Host::RunHeadless();
    if (!StartPs2()) {
        return 1;
    }
    Ps2Host::SkipWaits(true);
    MakeFolder();
    std::vector<std::pair<std::string, uint32_t>> names;
    std::vector<Bytes> files;
    for (int i = 1; i <= 10; i++) {
        names.push_back({StartupFile(i), static_cast<uint32_t>(i - 1)});
        files.push_back(Bytes(64));
    }
    Save("_DATA.AFS", MakeAfs(files));
    Save("GODHAND.FST", MakeListOf(names));
    Save("SLUS_215.03", MakeGameProgram());
    std::string error;
    if (!Copy::OpenGame(sFolder.string(), &error) || !Game_LoadData() || !Ps2Host::OpenWindow("Test")) {
        return 1;
    }
    Draw_OnPicture(OnPicture);
    Game_run();
    return 1;
}
