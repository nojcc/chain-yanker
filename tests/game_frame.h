// Draws pictures with the game's functions, without its startup and its main loop.
#ifndef TESTS_GAME_FRAME_H
#define TESTS_GAME_FRAME_H

#include <string>

#include "copy/copy.h"
#include "game/draw.h"
#include "game/game.h"
#include "game/text.h"
#include "game_memory.h"
#include "made_up_game.h"

extern "C" {
#include "game/data.h"
#include "godhand/gameWork.h"

void func_0030CAA0(void);
void func_0030ECF8(int keep);
void func_0015B0C0(void);
}

// Opens a small made-up game without files, and gets ready to draw.
inline void StartDrawing() {
    MakeFolder();
    Save("_DATA.AFS", MakeAfs({}));
    Save("GODHAND.FST", MakeListOf({}));
    Save("SLUS_215.03", MakeGameProgram());
    std::string error;
    CHECK(Copy::OpenGame(sFolder.string(), &error));
    CHECK(Game_LoadData());
    func_0030ECF8(0);
    D_007474A0.timeScale = 1;
    func_0031A0E8(D_00754C80);
}

inline void StopDrawing() {
    Game_Stop();
    Copy::CloseGame();
}

// Shows the last picture and starts the next one, in the order that the game does.
inline void DrawFrame() {
    func_0030CAA0();
    func_0031A538(reinterpret_cast<int*>(D_00754C80));
    D_007474A0.frame++;
    func_0015B0C0();
    func_0031A338(reinterpret_cast<DmaPktSet*>(D_00754C80));
    func_00150AA8(static_cast<char*>(PointerTo(0x004664A0))); // this prints how much room the textures take
}

#endif
