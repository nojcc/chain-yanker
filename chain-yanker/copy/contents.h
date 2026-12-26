#pragma once

#include <cstdint>
#include <span>
#include <string>
#include <vector>

#include "copy/file.h"

// What the game's files hold. Most are packs of parts, and docs/formats.md
// describes them and the parts that the port can read.
//
// The game trusts its files. These functions check them first, so that all they
// return is inside the data. They return false, after setting error, if the data
// is something else or damaged.
namespace Files {

using Data = std::span<const unsigned char>;

struct Part {
    std::string name; // up to 3 characters, or none
    Data data;        // empty if the pack has nothing in this place
};

bool ReadPack(Data data, std::vector<Part>* parts, std::string* error);

// An image whose pixels are numbers of colours in a palette.
struct Texture {
    int width = 0;
    int height = 0;
    int bits = 0;     // for each pixel, 4 or 8
    int pictures = 0; // a T32 file can have several, and this is the first one

    // As the file has them. Its pixels are either in rows, or in pages, of which this many are next to each other.
    Data pixels;
    Data palette;
    int pagesAcross = 0;
};

// Reads one texture, of any of the three kinds.
bool ReadTexture(Data data, Texture* texture, std::string* error);

// Gives the colour of each pixel, row by row from the top left on: red, green, blue and opacity, from the lowest byte
// to the highest. An opacity of 0x80 is full. Pixels that the file leaves out are 0.
std::vector<uint32_t> UnpackTexture(const Texture& texture);

// Textures have a kind of pack of their own.
bool ReadTexturePack(Data data, std::vector<Texture>* textures, std::string* error);

struct Model {
    struct Bone {
        float position[3];
        int parent; // -1 for none. It always comes before the bone
        int link;   // another bone, or -1
    };

    // Triangles that share a texture. The lists have one entry for each vertex,
    // and count from the start of the data.
    struct Piece {
        int texture;
        int vertices;
        uint32_t positions;
        uint32_t coordinates;
        uint32_t colors;
        uint32_t normals; // 0 if the piece has no weights
        uint32_t weights; // 0 if it's fixed to one bone
    };

    struct Mesh {
        std::string name;
        uint32_t flags;
        std::vector<Bone> bones;
        std::vector<Piece> pieces;
    };

    std::vector<Mesh> meshes;
};

bool ReadModel(Data data, Model* model, std::string* error);

// Reads one mesh of a model, from data that starts with its triangles' header. It gets no name and no flags, which are
// in the model's description of it.
bool ReadMesh(Data data, Model::Mesh* mesh, std::string* error);

// A piece's strips as separate triangles.
struct Triangles {
    struct Corner {
        float position[3];
        float u, v;     // a texture goes from 0 to 1, and repeats
        uint32_t color; // as in UnpackTexture
    };
    struct Bend {
        float normal[3];
        int bones[3];
        float shares[3]; // of each bone
    };

    std::vector<Corner> corners;
    std::vector<Bend> bends;  // one for each corner of a piece that can bend, or none
    std::vector<int> numbers; // three corners for each triangle. They go clockwise if the triangle faces the viewer
};

Triangles UnpackTriangles(Data data, const Model::Piece& piece);

struct Motion {
    enum Kind : int {
        kConstant = 0,  // one value
        kByteCurve = 1, // a curve through points, in bytes
        kShortCurve = 3,
        kFrames = 4, // a value for each frame
        kFloatCurve = 5,
    };

    struct Track {
        int bone;    // -1 for the whole model
        int channel; // 0 to 2 for the position, 3 to 5 for the angles, 6 to 8 for the size
        Kind kind;
        int points;    // of a curve
        float value;   // of a constant
        uint32_t data; // where the others start, from the start of the motion
    };

    int frames = 0;
    std::vector<Track> tracks;
};

bool ReadMotion(Data data, Motion* motion, std::string* error);

} // namespace Files
