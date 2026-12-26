// Drawing: a picture made of shapes with colours and textures, which the window shows.
//
// This takes the place of the console's graphics chip, but it isn't like it: there are no packets, registers or video
// memory. A program says what it draws, and a graphics card or the processor draws it (see ps2host/video.h).
//
// Colours have 4 bytes, as in the console's data: red, green, blue and opacity, from the lowest one to the highest. An
// opacity of 0x80 is full, and a texture times 0x80 stays as it is, so both can go up to almost twice as much.
//
// The threads of ps2host/os.h may use these. Any others have to take turns.
#ifndef PS2HOST_DRAWING_H
#define PS2HOST_DRAWING_H

namespace Ps2Host {

// Makes a texture from rows of colours, from the top left on, which are copied. Returns its number, or 0, after logging
// why, if that fails.
int MakeTexture(const void* colours, int width, int height);

// Shapes that were drawn with it keep it.
void FreeTexture(int texture);

// Starts a new picture, which is all in one colour, with nothing near. Places in it go from 0 to the width and the
// height, whatever its resolution is. That's the part that a television of 4 by 3 shows. A wider picture has more on
// both sides of it, at most as much again on each.
void StartPicture(int width, int height, unsigned int colour);

struct Corner {
    float x, y;
    float depth; // from 0, which is far away, to 1
    float u, v;  // the place in the texture, which goes from 0 to 1
    unsigned int colour;
};

// What a shape's colour does to the picture, by its opacity: it replaces what is there whatever the opacity is, mixes
// with it, adds to it, or takes away from it. An opacity above full mixes in less than nothing of the picture.
enum class Blend { kReplace, kMix, kAdd, kTakeAway };

// Which pixels of a shape are drawn, by how their opacity compares with a number from 0 to 0xFF.
enum class OpacityTest { kNever, kAll, kLess, kLessOrSame, kSame, kMoreOrSame, kMore, kOther };

// Which ones are drawn by how near they are, compared with the last ones drawn there.
enum class DepthTest { kAll, kNearerOrSame, kNearer };

struct Style {
    int texture = 0;                                 // or none. Its colours are multiplied by the shape's
    bool isSmooth = false;                           // mixes the colours of a texture that are next to each other
    bool repeatsAcross = false, repeatsDown = false; // the texture, instead of going on with the colours at its ends
    Blend blend = Blend::kReplace;
    OpacityTest opacityTest = OpacityTest::kAll;
    int opacity = 0;
    DepthTest depthTest = DepthTest::kAll;
    bool keepsSides = false; // leaves out what is on the sides that only a wide picture has
};

// Draws a strip of triangles: each corner from the third on makes one with the two before it. Colours, depths and
// places in the texture change evenly between the corners. A pixel is drawn if its top left corner is inside.
void DrawShape(const Corner* corners, int count, const Style& style);

// Finishes the picture and shows it in the window.
void ShowPicture();

} // namespace Ps2Host

#endif
