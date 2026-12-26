#include "copy/contents.h"

#include <bit>
#include <cmath>

#include "copy/files.h"

namespace Files {

// The parts of a file start at multiples of this, because packets are made of it.
static constexpr uint32_t kUnit = 16;

static bool Has(Data data, uint64_t offset, uint64_t size) {
    return offset <= data.size() && size <= data.size() - offset;
}

static uint32_t Read16(Data data, uint64_t offset) {
    return data[offset] | static_cast<uint32_t>(data[offset + 1]) << 8;
}

static uint32_t Read32(Data data, uint64_t offset) {
    return ReadLe32(&data[offset]);
}

static int ReadSigned16(Data data, uint64_t offset) {
    return static_cast<int16_t>(Read16(data, offset));
}

static float ReadFloat(Data data, uint64_t offset) {
    return std::bit_cast<float>(Read32(data, offset));
}

static bool Fail(std::string* error, const std::string& reason) {
    *error = reason;
    return false;
}

static std::string Numbered(const char* what, size_t i) {
    return what + std::to_string(i);
}

bool ReadPack(Data data, std::vector<Part>* parts, std::string* error) {
    parts->clear();
    const uint64_t count = data.size() < 4 ? 0 : Read32(data, 0);
    const uint64_t names = 4 + count * 4, start = names + count * 4;
    if (count == 0 || !Has(data, 0, start)) {
        return Fail(error, "it isn't a pack");
    }
    std::vector<Part> found(count);
    uint64_t last = start;
    bool hasParts = false;
    for (uint32_t i = 0; i < count; i++) {
        const Data name = data.subspan(names + i * 4, 4);
        size_t length = 0;
        while (length < 3 && ((name[length] >= 'A' && name[length] <= 'Z') ||
                              (name[length] >= '0' && name[length] <= '9') || name[length] == '_')) {
            length++;
        }
        for (size_t rest = length; rest < 4; rest++) {
            if (name[rest] != 0) {
                return Fail(error, Numbered("it isn't a pack: the wrong name for part ", i));
            }
        }
        found[i].name.assign(name.begin(), name.begin() + static_cast<std::ptrdiff_t>(length));

        const uint64_t offset = Read32(data, 4 + i * 4);
        hasParts |= length > 0 || offset != 0;
        if (offset == 0) {
            continue;
        }
        if (offset % kUnit != 0 || offset < last || offset > data.size()) {
            return Fail(error, Numbered("it isn't a pack: the wrong place for part ", i));
        }
        last = offset;
    }
    if (!hasParts) {
        return Fail(error, "it isn't a pack: it has no parts");
    }
    // A part goes on until the next place that has one. Two can share a place.
    uint64_t next = data.size(), end = data.size();
    for (uint64_t i = count; i-- > 0;) {
        const uint64_t offset = Read32(data, 4 + i * 4);
        if (offset == 0) {
            continue;
        }
        if (offset < next) {
            end = next;
            next = offset;
        }
        found[i].data = data.subspan(offset, end - offset);
    }
    *parts = std::move(found);
    return true;
}

// The kinds of texture, which func_00151630 tells apart like this.
enum class TextureKind { kTim2, kArranged, kPrepared, kPack };

static TextureKind KindOf(Data data) {
    if (data[0] == 'T') {
        if (data[3] == '3') {
            return data[5] == 6 ? TextureKind::kArranged : TextureKind::kTim2;
        }
        if (data[3] == '2') {
            return TextureKind::kTim2;
        }
        if (data[1] == 'M') {
            return TextureKind::kPack;
        }
    }
    return TextureKind::kPrepared;
}

// An image can be in the order that the PS2's graphics chip keeps its pixels in. Such a file has rows of words, 4 bytes
// each, for the chip to put in its memory, which is made of pages.
static constexpr int kPageWidth = 64, kPageHeight = 32; // in words

// The size of a page in pixels.
static constexpr int kPagePixels = 128;
static int PageRows(int bits) {
    return bits == 4 ? 128 : 64;
}

// The first image of a TIM2 file, or of one whose pixels are arranged for the graphics
// chip. The headers are the same.
static bool ReadTim2(Data data, bool isArranged, Texture* texture, std::string* error) {
    const uint32_t start = isArranged || data[5] == 0 ? 0x10 : 0x80;
    if (!Has(data, start, 0x20)) {
        return Fail(error, "it ends in the middle of its header");
    }
    const uint64_t pixels = Read32(data, start + 0x8);
    const uint32_t header = Read16(data, start + 0xC);
    const int type = data[start + 0x13];
    const int width = static_cast<int>(Read16(data, start + 0x14));
    const int height = static_cast<int>(Read16(data, start + 0x16));
    if ((type != 4 && type != 5) || width == 0 || height == 0) {
        return Fail(error, "it isn't an image with a palette");
    }
    const int bits = type == 4 ? 4 : 8;
    const uint64_t palette = bits == 4 ? 16 * 4 : 256 * 4;
    if ((start + header) % kUnit != 0 || pixels % kUnit != 0 ||
        static_cast<uint64_t>(width) * static_cast<uint64_t>(height) * static_cast<uint64_t>(bits) / 8 > pixels ||
        !Has(data, start + header + pixels, palette)) {
        return Fail(error, "its image is incomplete");
    }
    if (isArranged && (width % kPagePixels != 0 || height % PageRows(bits) != 0)) {
        return Fail(error, "its image isn't made of whole pages");
    }
    *texture = {width,
                height,
                bits,
                1,
                data.subspan(start + header, pixels),
                data.subspan(start + header + pixels, palette),
                isArranged ? width / kPagePixels : 0};
    return true;
}

// A T32 file. It has a value of the chip's register TEX0 for each picture, then lists of
// copies to video memory: one with all the pictures, and one for each palette. A copy is
// the registers for it, then the words.
static bool ReadPrepared(Data data, Texture* texture, std::string* error) {
    constexpr uint32_t kRegisters = 0x60;
    constexpr uint32_t kPaletteSize = 16; // in both directions
    if (!Has(data, 0, 0x28)) {
        return Fail(error, "it isn't a texture");
    }
    const uint32_t pictures = Read32(data, 0), tex0 = Read32(data, 0x20);
    const uint32_t format = tex0 >> 20 & 0x3F;
    const uint32_t widthPower = tex0 >> 26 & 0xF, heightPower = tex0 >> 30 | (Read32(data, 0x24) & 3) << 2;
    if ((format != 0x13 && format != 0x14) || widthPower > 10 || heightPower > 10 || pictures == 0) {
        return Fail(error, "it isn't a texture");
    }
    if (pictures >> 31) {
        return Fail(error, "it has addresses in place of offsets");
    }
    const uint32_t images = Read16(data, 0x10), palettes = Read16(data, 0x12);
    if (images == 0 || palettes != pictures || !Has(data, 0x20, pictures * uint64_t{0x18})) {
        return Fail(error, "it has the wrong number of pictures");
    }
    Data found[2];
    int pagesAcross = 0;
    for (uint32_t i = 0; i < images + palettes; i++) {
        const bool isPalette = i >= images;
        const uint64_t list = Read32(data, isPalette ? 0xC : 0x8);
        const uint32_t place = isPalette ? i - images : i;
        const uint64_t item = list + place * uint64_t{16};
        const uint64_t copy = Has(data, item, 16) ? list + Read32(data, item + 4) : data.size();
        if (list % kUnit != 0 || copy % kUnit != 0 || !Has(data, copy, kRegisters)) {
            return Fail(error, "its image or a palette is missing");
        }
        const uint32_t width = Read32(data, copy + 0x30) & 0xFFF, height = Read32(data, copy + 0x34) & 0xFFF;
        const uint64_t size = (Read32(data, copy + 0x50) & 0x7FFF) * uint64_t{16};
        const bool isRightShape =
            isPalette ? width == kPaletteSize && height == kPaletteSize : width != 0 && width % kPageWidth == 0;
        if ((data[copy + 0x17] & 0x3F) != 0 || !isRightShape || size == 0 || size != uint64_t{width} * height * 4 ||
            !Has(data, copy + kRegisters, size)) {
            return Fail(error, "its image or a palette is incomplete");
        }
        if (place == 0) {
            found[isPalette] = data.subspan(copy + kRegisters, size);
            pagesAcross = isPalette ? pagesAcross : static_cast<int>(width) / kPageWidth;
        }
    }
    *texture = {1 << widthPower, 1 << heightPower, format == 0x14 ? 4 : 8, static_cast<int>(pictures), found[0],
                found[1],        pagesAcross};
    return true;
}

// The place of a pixel among those of a file with pages. The chip fills a page in blocks of 8 by 8 words, and four rows
// of pixels in a block are two rows of words. A word has pixels from all four of them.
static uint64_t PlaceInPages(const Texture& texture, int x, int y) {
    const bool isSmall = texture.bits == 4;
    const int rows = PageRows(texture.bits);
    const int page = y / rows * ((texture.width + kPagePixels - 1) / kPagePixels) + x / kPagePixels;
    // Blocks with 4 bits a pixel are 32 by 16 pixels, and go down the page where the others go across.
    const int across = x % kPagePixels / (isSmall ? 32 : 16), down = y % rows / 16;
    const int blockX = isSmall ? down : across, blockY = isSmall ? across : down;
    // Two of each four rows have the halves of their 8 words the other way around.
    const int turn = (y / 2 + y / 4) % 2 * 4;
    const int wordX = page % texture.pagesAcross * kPageWidth + blockX * 8 + ((x % 8) ^ turn);
    const int wordY = page / texture.pagesAcross * kPageHeight + blockY * 8 + y % 16 / 4 * 2 + y % 2;
    const int pixelsInWord = 32 / texture.bits;
    const int part = x / 8 * 2 % pixelsInWord + y / 2 % 2;
    return static_cast<uint64_t>(wordY * texture.pagesAcross * kPageWidth + wordX) *
               static_cast<uint64_t>(pixelsInWord) +
           static_cast<uint64_t>(part);
}

std::vector<uint32_t> UnpackTexture(const Texture& texture) {
    // The chip takes 256 colours from blocks of 8 by 2 in rows of 16, and 16 colours from one block.
    const int rowLength = texture.palette.size() == 16 * 4 ? 8 : 16;
    uint32_t palette[256] = {};
    for (int i = 0; i < 1 << texture.bits; i++) {
        const int column = i % 8 + i / 16 % 2 * 8, row = i / 8 % 2 + i / 32 * 2;
        palette[i] = Read32(texture.palette, static_cast<uint64_t>(row * rowLength + column) * 4);
    }
    uint64_t rows = 0; // the next pixel, if they're in rows
    std::vector<uint32_t> colors;
    colors.reserve(static_cast<size_t>(texture.width) * static_cast<size_t>(texture.height));
    for (int y = 0; y < texture.height; y++) {
        for (int x = 0; x < texture.width; x++) {
            const uint64_t place = texture.pagesAcross > 0 ? PlaceInPages(texture, x, y) : rows++;
            const uint64_t byte = texture.bits == 4 ? place / 2 : place;
            if (byte >= texture.pixels.size()) {
                colors.push_back(0);
                continue;
            }
            // Of two pixels in a byte, the first has the lower half.
            const int value = texture.bits == 4 ? texture.pixels[byte] >> place % 2 * 4 & 0xF : texture.pixels[byte];
            colors.push_back(palette[value]);
        }
    }
    return colors;
}

bool ReadTexture(Data data, Texture* texture, std::string* error) {
    if (data.size() < 0x10) {
        return Fail(error, "it isn't a texture");
    }
    switch (KindOf(data)) {
    case TextureKind::kTim2:
        return ReadTim2(data, false, texture, error);
    case TextureKind::kArranged:
        return ReadTim2(data, true, texture, error);
    case TextureKind::kPrepared:
        return ReadPrepared(data, texture, error);
    case TextureKind::kPack:
        break;
    }
    return Fail(error, "it's a pack of textures");
}

bool ReadTexturePack(Data data, std::vector<Texture>* textures, std::string* error) {
    textures->clear();
    if (data.size() < 0x10 || KindOf(data) != TextureKind::kPack) {
        return Fail(error, "it isn't a pack of textures");
    }
    const uint64_t count = Read32(data, 0x4);
    // A key for each texture follows, but a pack can leave the keys out.
    const uint64_t start = 0x10 + count * 4;
    if (count == 0 || !Has(data, 0, start)) {
        return Fail(error, "it ends in the middle of its table");
    }
    std::vector<Texture> found(count);
    for (uint32_t i = 0; i < count; i++) {
        const uint64_t offset = Read32(data, 0x10 + i * 4);
        const uint64_t end = i + 1 < count ? Read32(data, 0x14 + i * 4) : data.size();
        if (offset % kUnit != 0 || offset < start || end < offset || end > data.size()) {
            return Fail(error, Numbered("it has the wrong place for texture ", i));
        }
        if (!ReadTexture(data.subspan(offset, end - offset), &found[i], error)) {
            return Fail(error, Numbered("it has a damaged texture: number ", i));
        }
    }
    *textures = std::move(found);
    return true;
}

// Models and motions start with the name of their format.
static bool HasFormatName(Data data) {
    if (data.size() < 8) {
        return false;
    }
    size_t length = 0;
    while (length < 4 &&
           ((data[length] >= 'a' && data[length] <= 'z') || (data[length] >= '0' && data[length] <= '9'))) {
        length++;
    }
    return length == 4 || (length > 0 && data[length] == 0);
}

static bool ReadBones(Data data, uint64_t offset, uint32_t count, std::vector<Model::Bone>* bones) {
    if (count == 0 || !Has(data, offset, count * uint64_t{16})) {
        return false;
    }
    for (uint32_t i = 0; i < count; i++, offset += 16) {
        const Model::Bone bone = {{ReadFloat(data, offset), ReadFloat(data, offset + 4), ReadFloat(data, offset + 8)},
                                  ReadSigned16(data, offset + 14),
                                  ReadSigned16(data, offset + 12)};
        if (!std::isfinite(bone.position[0]) || !std::isfinite(bone.position[1]) || !std::isfinite(bone.position[2]) ||
            bone.parent < -1 || bone.parent >= static_cast<int>(i) || bone.link < -1 ||
            bone.link >= static_cast<int>(count)) {
            return false;
        }
        bones->push_back(bone);
    }
    return true;
}

static bool ReadPiece(Data data, uint64_t offset, size_t bones, Model::Piece* piece) {
    if (offset % kUnit != 0 || !Has(data, offset, 0x20)) {
        return false;
    }
    const uint32_t vertices = Read16(data, offset + 0x14);
    const bool hasWeights = Read32(data, offset + 0x10) != 0;
    // The size of an entry in each list, in the order of their offsets.
    const uint32_t sizes[5] = {hasWeights ? 16u : 8u, 4, 4, 4, 8};
    uint32_t lists[5] = {};
    for (uint32_t i = 0; i < 5; i++) {
        const uint64_t list = Read32(data, offset + i * 4);
        if (list == 0 && !hasWeights && (i == 1 || i == 4)) {
            continue;
        }
        if (list < 0x20 || list % kUnit != 0 || !Has(data, offset + list, uint64_t{vertices} * sizes[i]) ||
            (!hasWeights && (i == 1 || i == 4))) {
            return false;
        }
        lists[i] = static_cast<uint32_t>(offset + list);
    }
    for (uint32_t i = 0; hasWeights && i < vertices * 8; i++) {
        // Four numbers of bones, each times four, and four percentages.
        const uint32_t bone = data[lists[4] + i];
        if (i % 8 < 4 && (bone % 4 != 0 || bone / 4 >= bones)) {
            return false;
        }
    }
    *piece = {data[offset + 0x16], static_cast<int>(vertices), lists[0], lists[2], lists[3], lists[1], lists[4]};
    return true;
}

// Reads the bones and the triangles of a mesh, whose header is at this offset.
static bool ReadTriangles(Data data, uint64_t offset, Model::Mesh* mesh, std::string* error) {
    if (offset % kUnit != 0 || !Has(data, offset, 0x20)) {
        return Fail(error, "it has the wrong place for its triangles");
    }
    const uint32_t pieces = Read16(data, offset + 0xA);
    if (pieces == 0 || !Has(data, offset + 0x20, pieces * uint64_t{4})) {
        return Fail(error, "it has no triangles");
    }
    if (!ReadBones(data, offset + Read32(data, offset + 0x4), Read16(data, offset + 0x8), &mesh->bones)) {
        return Fail(error, "it has the wrong bones");
    }
    mesh->pieces.resize(pieces);
    for (uint32_t i = 0; i < pieces; i++) {
        if (!ReadPiece(data, offset + Read32(data, offset + 0x20 + i * 4), mesh->bones.size(), &mesh->pieces[i])) {
            return Fail(error, "it has damaged triangles");
        }
    }
    return true;
}

bool ReadMesh(Data data, Model::Mesh* mesh, std::string* error) {
    Model::Mesh found = {};
    if (!ReadTriangles(data, 0, &found, error)) {
        return false;
    }
    *mesh = std::move(found);
    return true;
}

Triangles UnpackTriangles(Data data, const Model::Piece& piece) {
    // Each vertex has a fourth number next to its position. Its highest bit says that no triangle ends here, and the
    // others say which way the triangle faces.
    Triangles triangles;
    const bool bends = piece.weights != 0;
    for (int i = 0; i < piece.vertices; i++) {
        const uint64_t n = static_cast<uint64_t>(i);
        const uint64_t position = piece.positions + n * (bends ? 16 : 8);
        const uint64_t place = piece.coordinates + n * 4;
        const uint32_t mark = Read16(data, position + (bends ? 12 : 6));
        Triangles::Corner corner = {};
        for (uint64_t k = 0; k < 3; k++) {
            corner.position[k] = bends ? ReadFloat(data, position + k * 4)
                                       : static_cast<float>(ReadSigned16(data, position + k * 2)) / 100.0f;
        }
        if (bends) {
            Triangles::Bend bend = {};
            const uint64_t entry = piece.weights + n * 8;
            for (uint64_t k = 0; k < 3; k++) {
                bend.normal[k] = static_cast<float>(static_cast<int8_t>(data[piece.normals + n * 4 + k])) / 127.0f;
                bend.bones[k] = data[entry + 1 + k] / 4; // the first one doesn't count
                bend.shares[k] = static_cast<float>(data[entry + 4 + k]) / 100.0f;
            }
            triangles.bends.push_back(bend);
        }
        corner.u = static_cast<float>(ReadSigned16(data, place)) / 4096.0f;
        corner.v = static_cast<float>(ReadSigned16(data, place + 2)) / 4096.0f;
        corner.color = Read32(data, piece.colors + n * 4);
        triangles.corners.push_back(corner);
        if (i < 2 || (mark & 0x8000) != 0) {
            continue;
        }
        const int before = i - 1, first = i - 2;
        const bool isTurned = (mark & 0x7FFF) == 0;
        triangles.numbers.insert(triangles.numbers.end(), {isTurned ? before : first, isTurned ? first : before, i});
    }
    return triangles;
}

bool ReadModel(Data data, Model* model, std::string* error) {
    model->meshes.clear();
    if (!HasFormatName(data) || !Has(data, 0, 0x10) || Read32(data, 0x4) != 3) {
        return Fail(error, "it isn't a model");
    }
    const uint32_t count = Read16(data, 0x8);
    if (count == 0 || !Has(data, 0x10, count * uint64_t{4})) {
        return Fail(error, "it isn't a model");
    }
    std::vector<Model::Mesh> meshes(count);
    for (uint32_t i = 0; i < count; i++) {
        Model::Mesh& mesh = meshes[i];
        const uint64_t description = Read32(data, 0x10 + i * 4);
        if (description % kUnit != 0 || !Has(data, description, 0x70)) {
            return Fail(error, Numbered("it has the wrong place for mesh ", i));
        }
        for (uint32_t c = 0; c < 8 && data[description + 0x8 + c] != 0; c++) {
            mesh.name += static_cast<char>(data[description + 0x8 + c]);
        }
        mesh.flags = Read32(data, description + 0x34);

        // The offset can be negative.
        const int64_t start = static_cast<int64_t>(description) + static_cast<int32_t>(Read32(data, description));
        if (start < 0) {
            return Fail(error, Numbered("it has the wrong place for the triangles of mesh ", i));
        }
        std::string reason;
        if (!ReadTriangles(data, static_cast<uint64_t>(start), &mesh, &reason)) {
            return Fail(error, reason + Numbered(" in mesh ", i));
        }
    }
    model->meshes = std::move(meshes);
    return true;
}

bool ReadMotion(Data data, Motion* motion, std::string* error) {
    motion->tracks.clear();
    if (!HasFormatName(data)) {
        return Fail(error, "it isn't a motion");
    }
    const uint32_t frames = Read16(data, 0x4), count = data[0x6];
    if (frames == 0 || count == 0 || !Has(data, 0x8, count * uint64_t{12})) {
        return Fail(error, "it isn't a motion");
    }
    std::vector<Motion::Track> tracks;
    for (uint32_t i = 0; i < count; i++) {
        const uint64_t offset = 0x8 + i * 12;
        const uint32_t what = Read32(data, offset), value = Read32(data, offset + 8);
        const uint32_t points = what >> 16;
        // The motion of a model ends with a mark that counts as a track.
        if (what == 0xFFFFFF7F && i + 1 == count && i > 0) {
            break;
        }
        Motion::Track track = {static_cast<int8_t>(what & 0xFF),
                               static_cast<int>(what >> 8 & 0xF),
                               static_cast<Motion::Kind>(what >> 12 & 0xF),
                               static_cast<int>(points),
                               0.0f,
                               value};
        if (track.channel > 8) {
            return Fail(error, Numbered("it has the wrong channel for track ", i));
        }
        uint64_t size;
        switch (track.kind) {
        case Motion::kConstant:
            track.value = ReadFloat(data, offset + 8);
            track.data = 0;
            tracks.push_back(track);
            continue;
        // The curves in bytes and shorts start with six numbers, which turn the points into
        // values. Those of the first are half as wide as a float.
        case Motion::kByteCurve:
            size = 6 * 2 + points * uint64_t{4};
            break;
        case Motion::kShortCurve:
            size = 6 * 4 + points * uint64_t{8};
            break;
        case Motion::kFrames:
            size = 2 * 4 + frames * uint64_t{2};
            break;
        case Motion::kFloatCurve:
            size = points * uint64_t{16};
            break;
        default:
            return Fail(error, Numbered("it has an unknown kind of track: number ", i));
        }
        if ((points == 0 && track.kind != Motion::kFrames) || value % 4 != 0 || !Has(data, value, size)) {
            return Fail(error, Numbered("it's incomplete: track ", i));
        }
        tracks.push_back(track);
    }
    motion->frames = static_cast<int>(frames);
    motion->tracks = std::move(tracks);
    return true;
}

} // namespace Files
