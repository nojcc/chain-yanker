/* Setting up the display and starting each picture. The decompilation has no C for these functions, or it writes to the
 * PS2's registers.
 *
 * The game draws each picture into one buffer. At a vertical blank it copies the picture into another one, which is the
 * one that's shown, and makes it a little softer on the way, so that thin lines don't flicker on an interlaced
 * television. The port's renderer has buffers of its own and shows a picture as it is.
 *
 * The PAL sizes are left out. */
#include "bindings/system.h"
#include "game/data.h"
#include "game/draw.h"
#include "godhand/gameWork.h"
#include "godhand/gsPacket.h"

/* Clears the video memory, which the port doesn't have. */
void func_0030D258(void) {
}

/* Sets what depends on the screen's height. The original also makes the packet that copies the picture. */
void func_0030B870(int isHalf) {
    const float television = 480.0f;
    if (isHalf) {
        Ps2_LogWarning("The game asked for a picture of half the height, which the port doesn't have yet");
    }
    D_00586B80 = GS_WINDOW_CENTER - D_003C118C / 2;
    D_00586B88 = (float)D_003C118C / television;
}

/* The colour that the next picture starts with. */
static unsigned int sBackground;

/* Shows the last picture and starts the next, and takes the colour for the one after it from the game work. The original
 * fills in all of the display's registers, and the last picture shows at the vertical blank. */
void func_0030CB30(void) {
    Draw_ShowPicture();
    Draw_StartPicture(D_003C1180, D_003C118C, sBackground);
    sBackground = (unsigned int)D_007474A0.bgColor & 0xFFFFFF;
}
/* Describes the textures that effects draw into. The port doesn't have any of those effects yet. */
void func_0030CF10(void) {
}
