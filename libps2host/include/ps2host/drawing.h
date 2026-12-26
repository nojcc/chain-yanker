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
// with it, adds to it, or takes away from it. An opacity above full mixes in less than nothing of the picture. The
// fifth makes what is there brighter, up to twice as much at a full opacity, whatever the shape's colour is. The sixth
// moves what is there away from the shape's colour: at a full opacity, the difference between them is twice as large.
// The last one replaces what is there too, but then adds what was there, by the shape's opacity.
enum class Blend { kReplace, kMix, kAdd, kTakeAway, kBrighten, kContrast, kAddBehind };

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
    bool hidesFarther = true; // counts for the depth tests of what is drawn after it
    bool keepsSides = false;  // leaves out what is on the sides that only a wide picture has
};

// Draws a strip of triangles: each corner from the third on makes one with the two before it. Colours, depths and
// places in the texture change evenly between the corners. A pixel is drawn if its top left corner is inside.
void DrawShape(const Corner* corners, int count, const Style& style);

// A mesh is made of triangles in a space of their own. It stays as it is from one picture to the next, like the scenery
// of a level, and a graphics card keeps it.
struct MeshCorner {
    float x, y, z;
    float u, v;
    unsigned int colour;
};

// Makes a mesh, whose parts are copied. Each three of the numbers are the corners of a triangle. Returns the mesh's
// number, or 0, after logging why, if that fails.
int MakeMesh(const MeshCorner* corners, int cornerCount, const unsigned int* numbers, int numberCount);

// What each corner of a mesh that bends has as well: which way its surface faces, and the bones that move it, by their
// numbers. Each has a share of it, and all three shares add up to 1.
struct MeshBend {
    float normal[3];
    float shares[3];
    unsigned char bones[3];
};

constexpr int kMostBones = 80;

// The same for a mesh that bends, like a character. There are as many bends as corners.
int MakeMesh(const MeshCorner* corners, const MeshBend* bends, int cornerCount, const unsigned int* numbers,
             int numberCount);

// A picture that it was drawn in keeps it.
void FreeMesh(int mesh);

// What the parts of a mesh's colours are multiplied by.
struct Tint {
    float red = 1, green = 1, blue = 1, opacity = 1;
};

// A light that shines everywhere from the same direction.
struct Light {
    float direction[3] = {}; // that it shines in
    float red = 0, green = 0, blue = 0;
};

struct MeshStyle {
    Style style;

    // Turns a place in the mesh, (x, y, z, 1), into one in the picture. Each four numbers are a column: what x, y, z
    // and 1 are multiplied by. That gives x, y, the depth and the distance, where the first three are still to be
    // divided by the distance. After that, they are as in a Corner. What isn't between the depths 0 and 1 is left out.
    float matrix[16] = {};

    // For a mesh that bends: a matrix for each of its bones, like the one above. They turn places in the mesh and the
    // directions that it faces into those of a space that all bones share. The matrix above starts from there. They're
    // copied.
    const float* bones = nullptr;
    int boneCount = 0;

    // The lights on a mesh that bends. Its colours are multiplied by the sum of what comes from everywhere and of each
    // light, by how much a corner faces it. No part of a colour gets higher than 0xFF.
    bool isLit = false;
    Light lights[3];
    float everywhere[3] = {}; // red, green and blue

    bool hidesBacks = false; // leaves out triangles whose corners go counterclockwise in the picture

    Tint tint;
    float moveU = 0, moveV = 0; // added to the places in the texture

    // Fog: from the first distance on, a colour takes the place of the mesh's own more and more, until there's nothing
    // else at the second one. It's clear everywhere if they're the same. The opacity stays.
    float fogStart = 0, fogEnd = 0;
    unsigned int fogColour = 0;
};

// Draws triangles of a mesh, from the first one given on. Colours, places in the texture and the fog are those of the
// place in the mesh that a pixel shows.
void DrawMesh(int mesh, int first, int count, const MeshStyle& style);

// Finishes the picture and shows it in the window.
void ShowPicture();

} // namespace Ps2Host

#endif
