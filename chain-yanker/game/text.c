#include "game/text.h"

#include <stdarg.h>
#include <stdio.h>

#include <SDL3/SDL_log.h>

#include "game/decomp.h"
#include "game/draw.h"
#include "game/game.h"
#include "godhand/fileBuf.h"

/* The buffer that FileBuf_init loads the font into, and the one that text is
 * formatted in. */
enum { FONT_SIZE = 0x1000, TEXT_SIZE = 0x200 };

FileBuf D_0061B280;
char D_0061B298[TEXT_SIZE];
_Alignas(16) char D_004664A0[TEXTURE_MANAGER_SIZE];

static int sIsShown;

/* The decompilation's code passes arguments on as a char *, which can't hold every
 * system's va_list. It gets the address of one of these. */
typedef struct Arguments {
    va_list list;
} Arguments;

void func_002E0C80(int x, int y, int color, int group, int depth, const char* format, char* arguments);

void Game_ShowDebugText(int isShown) {
    sIsShown = isShown;
}

void Game_LoadFont(void) {
    if (!Game_LoadTexture(D_0061B280.buf, FONT_SIZE, FONT_IMAGE, FONT_PALETTE)) {
        SDL_LogWarn(SDL_LOG_CATEGORY_APPLICATION, "The debug text's font can't be read");
    }
}

void Game_ResetText(void) {
    D_0061B280.drawn = 0;
}

/* Returns 1 if a group's text is hidden. In the original that's always so. */
int func_002E0AD8(int group) {
    (void)group;
    return !sIsShown;
}

/* sprintf. This one also stops at the end of the buffer, and returns the length of
 * what's in it. */
int func_003A7AE8(char* to, const char* format, char* arguments) {
    const int length = vsnprintf(to, TEXT_SIZE - 1, format, ((Arguments*)arguments)->list);
    if (length < 0) {
        to[0] = '\0';
        return 0;
    }
    return length < TEXT_SIZE - 1 ? length : TEXT_SIZE - 2;
}

void printf_2E0DA8(int x, int y, int color, int group, const char* format, ...) {
    Arguments arguments;
    va_start(arguments.list, format);
    func_002E0C80(x, y, color, group, 0, format, (char*)&arguments);
    va_end(arguments.list);
}
