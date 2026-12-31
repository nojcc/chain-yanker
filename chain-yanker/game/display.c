/* Setting up the display and starting each picture. The original functions write to the PS2's registers or make packets
 * for its graphics chip.
 *
 * The game draws each picture into one buffer. At a vertical blank it copies the picture into another one, which is the
 * one that's shown, and makes it a little softer on the way, so that thin lines don't flicker on an interlaced
 * television. The port's renderer has buffers of its own and shows a picture as it is.
 *
 * The PAL sizes are left out. */
#include "bindings/system.h"
#include "game/data.h"
#include "game/draw.h"
#include "godhand/cFilterTag.h"
#include "godhand/cScrSpriteDraw.h"
#include "godhand/gameWork.h"
#include "godhand/gsPacket.h"

extern float D_003C1190, D_003C119C, D_003C11A0, D_00586B84, D_00586B88;
extern int D_003C1198, D_003C11C4;

/* Clears the video memory, which the port doesn't have. */
void func_0030D258(void) {
}

/* Sets everything that depends on how many lines a picture has. The original also makes the packet that copies the
 * picture. */
void func_0030B870(int isHalf) {
    if (!isHalf) {
        D_003C1180 = 512;
        D_003C1184 = 512.0f;
        D_003C118C = 448;
        D_003C1190 = 448.0f;
        D_003C11C4 = 448;
        D_003C1198 = 512;
        D_003C119C = 512.0f;
        D_003C11A0 = 256.0f;
        D_00586B80 = 1824;
        D_00586B84 = 1824.0f;
        D_003C11B4 = 256;
        D_003C11B8 = 9;
        D_003C11BC = 8;
        D_00586B88 = 448.0f / 480.0f;
        D_003C11C8 = 0x400;
        D_003C11AC = 0x2800;
        D_003C1188 = D_003C1180;
        D_003C1194 = D_003C118C;
    } else {
        Ps2_LogWarning("The game asked for a picture of half the height, which the port doesn't stretch yet");
        D_003C118C = 224;
        D_003C1190 = 224.0f;
        D_003C1198 = 256;
        D_003C119C = 256.0f;
        D_003C11A0 = 128.0f;
        D_00586B80 = 1936;
        D_00586B84 = 1936.0f;
        D_003C11B4 = 128;
        D_003C11B8 = 8;
        D_003C11BC = 7;
        D_00586B88 = 224.0f / 480.0f;
        D_003C11C8 = 0x200;
        D_003C11AC = 0x1500;
    }
}

/* The colour that the next picture starts with. */
static unsigned int sBackground;

/* Shows the last picture and starts the next, and takes the colour for the one after it from the game work. The
 * original fills in all of the display's registers, and the last picture shows at the vertical blank. */
void func_0030CB30(void) {
    Draw_ShowPicture();
    Draw_StartPicture(D_003C1180, D_003C118C, sBackground);
    sBackground = (unsigned int)D_007474A0.bgColor & 0xFFFFFF;
}
/* Describes the textures that effects draw into. The port doesn't have any of those effects yet. */
void func_0030CF10(void) {
}
