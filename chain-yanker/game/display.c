/* Setting up the display and starting each picture. The decompilation has no C for these functions, or it writes to the
 * PS2's registers.
 *
 * The game draws each picture into one buffer. At a vertical blank it copies the picture into another one, which is the
 * one that's shown, and makes it a little softer on the way, so that thin lines don't flicker on an interlaced
 * television. The port's renderer has buffers of its own and shows a picture as it is.
 *
 * The PAL sizes are left out. */
#include "game/data.h"
#include "game/draw.h"
#include "godhand/gameWork.h"
#include "godhand/gsPacket.h"

/* The colour that the next picture starts with. */
static unsigned int sBackground;

/* Clears the video memory, which the port doesn't have. */
void func_0030D258(void) {
}

/* Sets what depends on the screen's height. The original also makes the packet that copies the picture. */
void func_0030B870(int isHalf) {
    const float television = 480.0f;
    (void)isHalf;
    D_00586B80 = GS_WINDOW_CENTER - D_003C118C / 2;
    D_00586B88 = (float)D_003C118C / television;
}

/* Takes the colour for the next picture from the game work. The original fills in all of the display's registers. */
void func_0030CB30(void) {
    sBackground = (unsigned int)D_007474A0.bgColor & 0xFFFFFF;
}

void func_0030CAA0(void) {
    func_0030B870(0);
    Draw_StartPicture(D_003C1180, D_003C118C, sBackground);
    func_0030CB30();
}

/* Describes the textures that effects draw into. The port doesn't have any of those effects yet. */
void func_0030CF10(void) {
}
