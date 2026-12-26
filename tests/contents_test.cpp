// Checks the reader of what the game's files hold, on made-up packs, textures, models and
// motions, whole and damaged.
#include <algorithm>
#include <functional>
#include <memory>
#include <set>
#include <string>
#include <vector>

#include <SDL3/SDL_main.h>

#include "copy/contents.h"
#include "copy/files.h"
#include "made_up_model.h"

using Files::Data;

// Why a reader refuses the data, or nothing if it doesn't.
template <class Result> static std::string Refusal(bool (*read)(Data, Result*, std::string*), const Bytes& data) {
    Result result;
    std::string error;
    if (read(data, &result, &error)) {
        CHECK(error.empty());
        return "";
    }
    CHECK(!error.empty());
    return error;
}

static bool Mentions(const std::string& text, const char* word) {
    return text.find(word) != std::string::npos;
}

// Tries every shorter length, and wrong values everywhere. Each piece of data has a block
// of memory of its own, so that the run-time checks find any read outside it.
static void TryDamage(const Bytes& good, const std::function<void(Data)>& read) {
    for (size_t size = 0; size < good.size(); size += size < 0x200 ? 1 : 61) {
        const std::unique_ptr<unsigned char[]> data(new unsigned char[size]);
        std::copy_n(good.begin(), size, data.get());
        read({data.get(), size});
    }
    const std::unique_ptr<unsigned char[]> data(new unsigned char[good.size()]);
    std::copy(good.begin(), good.end(), data.get());
    for (size_t i = 0; i < good.size(); i += i < 0x400 ? 1 : 37) {
        for (const int value : {0x00, 0x01, 0x10, 0x7F, 0x80, 0xF0, 0xFF}) {
            data[i] = static_cast<unsigned char>(value);
            read({data.get(), good.size()});
        }
        data[i] = good[i];
    }
}

// Five parts: 48 bytes, nothing, two that share 32 bytes, one of them without a name, and 16 bytes.
static Bytes MakeMixedPack() {
    Bytes data = Words({5, 0x30, 0, 0x60, 0x60, 0x80});
    for (const char* name : {"ABC", "", "X_1", "", "D"}) {
        data.resize(data.size() + 4);
        std::memcpy(&data[data.size() - 4], name, std::strlen(name));
    }
    data.resize(0x90);
    std::fill(data.begin() + 0x30, data.end(), static_cast<unsigned char>(0x11));
    return data;
}

static void TestPacks() {
    const Bytes good = MakeMixedPack();
    std::vector<Files::Part> parts;
    std::string error;
    CHECK(Files::ReadPack(good, &parts, &error));
    CHECK(parts.size() == 5);
    const std::vector<std::pair<std::string, size_t>> expected = {
        {"ABC", 48}, {"", 0}, {"X_1", 32}, {"", 32}, {"D", 16}};
    for (size_t i = 0; i < parts.size() && i < expected.size(); i++) {
        CHECK(parts[i].name == expected[i].first && parts[i].data.size() == expected[i].second);
    }
    CHECK(parts[0].data.data() == good.data() + 0x30 && parts[4].data.data() == good.data() + 0x80);
    CHECK(parts[2].data.data() == good.data() + 0x60 && parts[3].data.data() == good.data() + 0x60);

    const auto change = [&good](size_t offset, uint32_t value) {
        Bytes data = good;
        Put32(&data, offset, value);
        return Refusal(Files::ReadPack, data);
    };
    CHECK(change(0, 0) != "" && change(0, 0x12) != "" && change(0, 0xFFFFFFFF) != "");
    CHECK(Mentions(change(4, 0x38), "part 0"));          // not a multiple of 16
    CHECK(Mentions(change(4, 0x20), "part 0"));          // in the table
    CHECK(Mentions(change(0x10, 0x50), "part 3"));       // before the last one
    CHECK(Mentions(change(0x14, 0xA0), "part 4"));       // after the end
    CHECK(change(0x14, 0x90) == "");                     // empty, at the end
    CHECK(Mentions(change(0x18, 0x41424344), "part 0")); // four letters
    CHECK(Mentions(change(0x18, 0x00410041), "part 0")); // a letter after the end
    CHECK(Mentions(change(0x18, 0x00000061), "part 0")); // not a capital
    CHECK(Refusal(Files::ReadPack, Words({2, 0, 0, 0, 0})) != "");
    CHECK(Refusal(Files::ReadPack, Words({2, 0, 0, 0x41, 0})) == "");

    TryDamage(good, [&](Data data) {
        if (Files::ReadPack(data, &parts, &error)) {
            for (const Files::Part& part : parts) {
                CHECK(part.data.empty() || (part.data.data() >= data.data() + 4 &&
                                            part.data.data() + part.data.size() <= data.data() + data.size()));
            }
        }
    });
}

static bool Is(const Bytes& data, int width, int height, int bits, int pictures) {
    Files::Texture texture;
    std::string error;
    return Files::ReadTexture(data, &texture, &error) && texture.width == width && texture.height == height &&
           texture.bits == bits && texture.pictures == pictures;
}

// A file whose pixels are arranged for the chip. The headers are those of TIM2.
static Bytes MakeArranged(int type, int width, int height) {
    Bytes data = MakeImage(type, width, height, Bytes(static_cast<size_t>(width * height * (type - 3) / 2)),
                           Bytes(type == 4 ? 64 : 1024));
    data[3] = '3';
    data[5] = 6;
    return data;
}

static void TestTextures() {
    const Bytes tim2 = MakeImage(4, 32, 16, Bytes(256), Bytes(64));
    const Bytes aligned = MakeImage(5, 16, 16, Bytes(256), Bytes(1024), true);
    const Bytes arranged = MakeArranged(5, 128, 64);
    const Bytes image = MakeUpload(0, 1, 64, 32, Bytes(8192)), palette = MakeUpload(0, 1, 16, 16, Bytes(1024));
    const Bytes prepared = MakePrepared(7, 6, 8, image, {palette, palette, palette});
    CHECK(Is(tim2, 32, 16, 4, 1));
    CHECK(Is(aligned, 16, 16, 8, 1));
    CHECK(Is(arranged, 128, 64, 8, 1));
    CHECK(Is(MakeArranged(4, 256, 128), 256, 128, 4, 1));
    CHECK(Is(prepared, 128, 64, 8, 3));
    CHECK(Is(MakePrepared(5, 5, 4, image, {palette}), 32, 32, 4, 1));

    const auto change = [&prepared](size_t offset, uint32_t value) {
        Bytes data = prepared;
        Put32(&data, offset, value);
        return Refusal(Files::ReadTexture, data);
    };
    const size_t first = 0x70, copy = first + 0x10; // its list of images, and the copy
    CHECK(prepared.size() == first + 0x10 + 0x60 + 8192 + 3 * (0x10 + 0x60 + 1024));
    CHECK(Mentions(change(0, 0x80000003), "addresses"));
    CHECK(change(0, 0) != "" && change(0x10, 0x00030000) != "" && change(0x10, 0x00020001) != "");
    CHECK(change(0x20, 2u << 14 | 0x13u << 20 | 11u << 26) != "");    // wider than the chip can use
    CHECK(change(0x20, 0) != "");                                     // a texture without a palette
    CHECK(Mentions(change(0x8, 0x78), "missing"));                    // not a multiple of 16
    CHECK(Mentions(change(0x8, 0xFFFFFFF0), "missing"));              // after the end
    CHECK(Mentions(change(first + 4, 0xFFFFFFF0), "missing"));        // after the end
    CHECK(Mentions(change(copy + 0x14, 0x01010000), "incomplete"));   // copied in another format
    CHECK(Mentions(change(copy + 0x30, 65), "incomplete"));           // wider than its pixels
    CHECK(Mentions(change(copy + 0x50, 0x8000 | 513), "incomplete")); // more pixels than its size
    CHECK(Mentions(Refusal(Files::ReadTexture, Bytes(prepared.begin(), prepared.end() - 1)), "incomplete"));
    // Copies of another shape than all the game's files have
    const Bytes half = MakeUpload(0, 1, 32, 64, Bytes(8192)), small = MakeUpload(0, 1, 8, 2, Bytes(64));
    CHECK(Mentions(Refusal(Files::ReadTexture, MakePrepared(7, 6, 8, half, {palette})), "incomplete"));
    CHECK(Mentions(Refusal(Files::ReadTexture, MakePrepared(7, 6, 4, image, {small})), "incomplete"));
    for (const Bytes& part : {MakeArranged(5, 128, 32), MakeArranged(5, 64, 64), MakeArranged(4, 128, 64)}) {
        CHECK(Mentions(Refusal(Files::ReadTexture, part), "whole pages"));
    }

    // A pack: the offsets, then a number of 64 bits for each.
    Bytes pack = Words({0x00584D54, 3, 0, 0, 0x40, 0, 0, 0, 7, 0, 8, 0, 9, 0, 0, 0});
    std::vector<size_t> places;
    for (const Bytes& each : {tim2, arranged, prepared}) {
        places.push_back(pack.size());
        Put32(&pack, 0x10 + (places.size() - 1) * 4, static_cast<uint32_t>(pack.size()));
        Append(&pack, each);
        pack.resize((pack.size() + 15) / 16 * 16);
    }
    std::vector<Files::Texture> textures;
    std::string error;
    CHECK(Files::ReadTexturePack(pack, &textures, &error) && textures.size() == 3);
    CHECK(textures[0].width == 32 && textures[1].height == 64 && textures[2].pictures == 3);
    CHECK(Mentions(Refusal(Files::ReadTexture, pack), "pack"));
    CHECK(Refusal(Files::ReadTexturePack, tim2) != "");
    for (const uint32_t place : {0x10u, 0x48u, static_cast<uint32_t>(places[2]), 0xFFFFFFF0u}) {
        Bytes bad = pack;
        Put32(&bad, 0x10, place);
        CHECK(Mentions(Refusal(Files::ReadTexturePack, bad), "texture 0"));
    }
    Bytes bad = pack;
    bad[places[1] + 0x23] = 3;
    CHECK(Mentions(Refusal(Files::ReadTexturePack, bad), "number 1"));

    // What is read to unpack a texture only depends on these numbers, so once is enough for each combination of them.
    std::set<std::vector<ptrdiff_t>> unpacked;
    const auto read = [&](Data data) {
        Files::Texture texture;
        if (Files::ReadTexture(data, &texture, &error) &&
            unpacked
                .insert({std::ssize(data), texture.width, texture.height, texture.bits, texture.pagesAcross,
                         texture.pixels.data() - data.data(), std::ssize(texture.pixels),
                         texture.palette.data() - data.data(), std::ssize(texture.palette)})
                .second) {
            const size_t count = static_cast<size_t>(texture.width) * static_cast<size_t>(texture.height);
            CHECK(Files::UnpackTexture(texture).size() == count);
        }
        Files::ReadTexturePack(data, &textures, &error);
    };
    for (const Bytes& each : {tim2, aligned, arranged, prepared, pack}) {
        TryDamage(each, read);
    }
}

static std::vector<uint32_t> Unpack(const Bytes& file) {
    Files::Texture texture;
    std::string error;
    CHECK(Files::ReadTexture(file, &texture, &error));
    return Files::UnpackTexture(texture);
}

// A palette whose colours are their own numbers. In every 32 of its 256 colours, the second and the third 8 trade
// places. A T32 file with 16 colours has the first two rows of that.
static Bytes MakeNumbers() {
    Bytes palette(1024);
    for (uint32_t i = 0; i < 256; i++) {
        Put32(&palette, (i % 32 / 8 == 1 ? i + 8 : i % 32 / 8 == 2 ? i - 8 : i) * 4, i);
    }
    return palette;
}

// Finds where each pixel of a texture is in its file, counted in pixels. It makes files whose pixels are parts of the
// numbers of their places.
static std::vector<uint32_t> FindPlaces(int bits, size_t size, const std::function<Bytes(const Bytes&)>& make) {
    std::vector<uint32_t> places;
    for (int shift = 0; shift < 16; shift += bits) {
        Bytes pixels(size);
        for (size_t i = 0; i < size * 8 / static_cast<size_t>(bits); i++) {
            const size_t part = i >> shift & ((1u << bits) - 1);
            pixels[i * static_cast<size_t>(bits) / 8] |=
                static_cast<unsigned char>(bits == 4 ? part << i % 2 * 4 : part);
        }
        const std::vector<uint32_t> found = Unpack(make(pixels));
        places.resize(found.size());
        for (size_t i = 0; i < found.size(); i++) {
            places[i] |= found[i] << shift;
        }
    }
    return places;
}

// Whether a texture has every pixel of its file once.
static bool HasAll(std::vector<uint32_t> places) {
    std::sort(places.begin(), places.end());
    for (uint32_t i = 0; i < places.size(); i++) {
        if (places[i] != i) {
            return false;
        }
    }
    return true;
}

struct Place {
    int x, y;
    uint32_t place;
};

static bool HasPlaces(const std::vector<uint32_t>& places, int width, const std::vector<Place>& expected) {
    return std::all_of(expected.begin(), expected.end(), [&](const Place& each) {
        return places[static_cast<size_t>(each.y * width + each.x)] == each.place;
    });
}

// The places were worked out by hand from the way the PS2's graphics chip arranges its memory.
static void TestPixels() {
    const Bytes numbers = MakeNumbers(), palette = MakeUpload(0, 1, 16, 16, numbers);
    Bytes few(64);
    for (uint32_t i = 0; i < 16; i++) {
        Put32(&few, i * 4, i);
    }
    const auto arrange = [](Bytes image) {
        image[3] = '3';
        image[5] = 6;
        return image;
    };

    // In rows, the first of two pixels in a byte has the lower half.
    std::vector<uint32_t> places =
        FindPlaces(8, 32 * 16, [&](const Bytes& pixels) { return MakeImage(5, 32, 16, pixels, numbers); });
    CHECK(HasAll(places) && std::is_sorted(places.begin(), places.end()));
    places = FindPlaces(4, 32 * 16 / 2, [&](const Bytes& pixels) { return MakeImage(4, 32, 16, pixels, few); });
    CHECK(HasAll(places) && std::is_sorted(places.begin(), places.end()));

    // One page of 128 by 64 pixels, in blocks of 16 by 16
    const std::vector<Place> bytes = {{0, 0, 0},   {1, 0, 4},     {8, 0, 2},      {0, 1, 256},
                                      {0, 2, 17},  {4, 2, 1},     {0, 4, 528},    {0, 6, 513},
                                      {16, 0, 32}, {0, 16, 2048}, {15, 15, 1823}, {127, 63, 8191}};
    places = FindPlaces(8, 8192, [&](const Bytes& pixels) { return arrange(MakeImage(5, 128, 64, pixels, numbers)); });
    CHECK(HasAll(places) && HasPlaces(places, 128, bytes));
    const auto prepare = [&](int widthPower, int heightPower, int bits, uint32_t across, uint32_t down) {
        return FindPlaces(bits, across * down * 4, [&](const Bytes& pixels) {
            return MakePrepared(widthPower, heightPower, bits, MakeUpload(0, 1, across, down, pixels), {palette});
        });
    };
    CHECK(prepare(7, 6, 8, 64, 32) == places);

    // One of 128 by 128 pixels, in blocks of 32 by 16
    const std::vector<Place> halves = {{0, 0, 0},      {8, 0, 2},   {24, 0, 6},    {0, 2, 33},
                                       {31, 15, 3647}, {0, 16, 64}, {32, 0, 4096}, {127, 127, 16383}};
    places = FindPlaces(4, 8192, [&](const Bytes& pixels) { return arrange(MakeImage(4, 128, 128, pixels, few)); });
    CHECK(HasAll(places) && HasPlaces(places, 128, halves));
    CHECK(prepare(7, 7, 4, 64, 32) == places);

    // Two pages that are next to each other in the file, or one after the other
    places = FindPlaces(8, 16384, [&](const Bytes& pixels) { return arrange(MakeImage(5, 256, 64, pixels, numbers)); });
    CHECK(HasAll(places) &&
          HasPlaces(places, 256, {{0, 0, 0}, {1, 0, 4}, {128, 0, 256}, {0, 1, 512}, {255, 63, 16383}}));
    CHECK(prepare(8, 6, 8, 128, 32) == places);
    places = prepare(8, 6, 8, 64, 64);
    CHECK(HasAll(places) && HasPlaces(places, 256, {{0, 0, 0}, {0, 1, 256}, {128, 0, 8192}, {255, 63, 16383}}));

    // A texture that is smaller than a page, and one that is larger than its file
    CHECK(HasPlaces(prepare(5, 4, 4, 64, 32), 32, {{0, 0, 0}, {8, 0, 2}, {0, 2, 33}, {31, 15, 3647}}));
    const std::vector<uint32_t> part =
        Unpack(MakePrepared(7, 7, 8, MakeUpload(0, 1, 64, 32, Bytes(8192, 9)), {palette}));
    CHECK(std::count(part.begin(), part.begin() + 8192, 9u) == 8192 &&
          std::count(part.begin() + 8192, part.end(), 0u) == 8192);

    // Every number of a colour, where the palette's own colours are the numbers of their places
    Bytes entries(1024), all;
    for (uint32_t i = 0; i < 256; i++) {
        Put32(&entries, i * 4, i);
        all.push_back(static_cast<unsigned char>(i));
    }
    const std::vector<uint32_t> colors = Unpack(MakeImage(5, 16, 16, all, entries));
    for (const auto& [number, entry] :
         {std::pair{0u, 0u}, {7u, 7u}, {8u, 16u}, {16u, 8u}, {24u, 24u}, {40u, 48u}, {255u, 255u}}) {
        CHECK(colors[number] == entry);
    }
    const Bytes image = MakeUpload(0, 1, 64, 32, Bytes(8192, 0x8F)); // 15 and 8 in turn
    const std::vector<uint32_t> two = Unpack(MakePrepared(7, 7, 4, image, {MakeUpload(0, 1, 16, 16, entries)}));
    CHECK(std::count(two.begin(), two.end(), 23u) == 8192 && std::count(two.begin(), two.end(), 16u) == 8192);
}

static void TestModels() {
    const Bytes one = Words({0, 0, 0, Pair(-1, -1)});
    const Bytes two = Words({Float(1), Float(2), Float(3), Pair(1, -1), Float(4), Float(-5), 0, Pair(-1, 0)});
    const Bytes good = MakeModel({{"box", 0x10, one, {MakePiece(2, 5, false), MakePiece(3, 40, false)}},
                                  {"longname", 0x2000, two, {MakePiece(7, 9, true)}}});
    Files::Model model;
    std::string error;
    CHECK(Files::ReadModel(good, &model, &error));
    CHECK(model.meshes.size() == 2);
    const Files::Model::Mesh &box = model.meshes[0], &body = model.meshes[1];
    CHECK(box.name == "box" && box.flags == 0x10 && box.bones.size() == 1 && box.pieces.size() == 2);
    CHECK(box.pieces[0].texture == 2 && box.pieces[0].vertices == 5 && box.pieces[1].vertices == 40);
    CHECK(box.pieces[0].normals == 0 && box.pieces[0].weights == 0);
    // After the header, the list of meshes, the mesh's own header, two pieces and a bone.
    CHECK(box.pieces[0].positions == 0x20 + 0x30 + 0x10 + 0x20);
    CHECK(box.pieces[0].coordinates == box.pieces[0].positions + 48);
    CHECK(box.pieces[0].colors == box.pieces[0].coordinates + 32);
    CHECK(body.name == "longname" && body.bones.size() == 2 && body.pieces.size() == 1);
    CHECK(body.bones[0].parent == -1 && body.bones[0].link == 1 && body.bones[1].parent == 0);
    CHECK(body.bones[0].position[2] == 3.0f && body.bones[1].position[1] == -5.0f);
    const Files::Model::Piece& skin = body.pieces[0];
    CHECK(skin.normals == skin.positions + 9 * 16 && skin.coordinates == skin.normals + 48);
    CHECK(skin.weights == skin.colors + 48 && good[skin.weights + 1] == 4 && good[skin.weights + 5] == 40);

    const auto refuses = [](const Bytes& data, const char* word) {
        return Mentions(Refusal(Files::ReadModel, data), word);
    };
    const auto change = [&good](size_t offset, uint32_t value) {
        Bytes data = good;
        Put32(&data, offset, value);
        return data;
    };
    CHECK(refuses(change(0, 0x006C644D), "model")); // a capital in the format's name
    CHECK(refuses(change(4, 2), "model"));          // another version
    CHECK(refuses(change(8, 0), "model"));
    CHECK(refuses(change(0x14, static_cast<uint32_t>(good.size()) - 0x60), "mesh 1"));
    const size_t description = good.size() - 0xE0;
    CHECK(refuses(change(description, 0x80000000), "mesh 0"));
    CHECK(refuses(change(description, 0x40), "mesh 0"));
    CHECK(refuses(MakeModel({{"a", 0, {}, {MakePiece(0, 3, false)}}}), "bones"));
    CHECK(refuses(MakeModel({{"a", 0, one, {}}}), "no triangles"));
    CHECK(refuses(MakeModel({{"a", 0, one, {MakePiece(0, 3, true)}}}), "damaged triangles")); // the second bone
    CHECK(refuses(MakeModel({{"a", 0, Words({0, 0, 0, Pair(-1, 0)}), {MakePiece(0, 3, false)}}}), "bones"));
    CHECK(refuses(MakeModel({{"a", 0, Words({0, 0, 0, Pair(1, -1)}), {MakePiece(0, 3, false)}}}), "bones"));
    CHECK(refuses(MakeModel({{"a", 0, Words({0x7FC00000, 0, 0, Pair(-1, -1)}), {MakePiece(0, 3, false)}}}), "bones"));
    // Normals without weights, weights without normals, and a list that isn't there.
    for (const auto& [list, value, hasWeights] : std::vector<std::tuple<size_t, uint32_t, bool>>{
             {4, 0x20, false}, {4, 0, true}, {0, 0, false}, {8, 0, false}, {12, 0x7FFFFFF0, false}, {8, 0x24, false}}) {
        Bytes piece = MakePiece(0, 3, hasWeights);
        Put32(&piece, list, value);
        CHECK(refuses(MakeModel({{"a", 0, two, {piece}}}), "damaged triangles"));
    }

    TryDamage(good, [&](Data data) {
        if (!Files::ReadModel(data, &model, &error)) {
            return;
        }
        for (const Files::Model::Mesh& mesh : model.meshes) {
            for (const Files::Model::Piece& piece : mesh.pieces) {
                const size_t count = static_cast<size_t>(piece.vertices), isSkin = piece.weights != 0;
                CHECK(piece.positions + count * (isSkin ? 16 : 8) <= data.size());
                CHECK(piece.coordinates + count * 4 <= data.size() && piece.colors + count * 4 <= data.size());
                CHECK(piece.normals + count * 4 * isSkin <= data.size());
                CHECK(piece.weights + count * 8 * isSkin <= data.size());
            }
        }
    });
}

static uint32_t TrackOf(int bone, int channel, int kind, int points) {
    return static_cast<uint32_t>(bone & 0xFF) | static_cast<uint32_t>(channel) << 8 |
           static_cast<uint32_t>(kind) << 12 | static_cast<uint32_t>(points) << 16;
}

// One track of each kind, then the mark that ends them.
static Bytes MakeMotion() {
    constexpr uint32_t kMark = 0xFFFFFF7F;
    const uint32_t start = 8 + 6 * 12;
    const uint32_t sizes[4] = {12 + 3 * 4, 24 + 2 * 8, 8 + 10 * 2, 2 * 16};
    Bytes data = Words({0x0074746D, Pair(10, 6), TrackOf(-1, 0, 0, 1), 0, Float(2.5f)});
    uint32_t place = start;
    const uint32_t tracks[4] = {TrackOf(-1, 2, 1, 3), TrackOf(0, 3, 3, 2), TrackOf(0, 5, 4, 10), TrackOf(100, 8, 5, 2)};
    for (int i = 0; i < 4; i++) {
        Append(&data, Words({tracks[i], 0, place}));
        place += sizes[i];
    }
    Append(&data, Words({kMark, 0, 0}));
    data.resize(place);
    return data;
}

// A mesh by itself, and which triangles its strips make.
static void TestTriangles() {
    const Bytes one = Words({0, 0, 0, Pair(-1, -1)});
    const Bytes model = MakeModel({{"quad", 0, one, {MakeQuad(1, 1.5f, 0x80402010)}}});
    const Data data = Data(model).subspan(0x20); // after the header and the list of one mesh
    Files::Model::Mesh mesh;
    std::string error;
    CHECK(Files::ReadMesh(data, &mesh, &error));
    CHECK(mesh.pieces.size() == 1 && mesh.pieces[0].texture == 1 && mesh.bones.size() == 1);
    const Files::Triangles triangles = Files::UnpackTriangles(data, mesh.pieces[0]);
    CHECK(triangles.corners.size() == 4);
    CHECK((triangles.numbers == std::vector<int>{0, 1, 2, 2, 1, 3}));
    const float expected[4][4] = {{-1.5f, 1.5f, 0, 0}, {1.5f, 1.5f, 1, 0}, {-1.5f, -1.5f, 0, 1}, {1.5f, -1.5f, 1, 1}};
    for (size_t i = 0; i < 4 && i < triangles.corners.size(); i++) {
        const Files::Triangles::Corner& corner = triangles.corners[i];
        CHECK(corner.position[0] == expected[i][0] && corner.position[1] == expected[i][1]);
        CHECK(corner.position[2] == 0 && corner.u == expected[i][2] && corner.v == expected[i][3]);
        CHECK(corner.color == 0x80402010);
    }
    CHECK(triangles.bends.empty());

    // One that bends has its positions in floats, 16 bytes each, then normals from -127 to 127.
    Bytes piece = MakePiece(0, 3, true);
    const float places[3][3] = {{0.5f, 2, -1}, {4, 0.25f, 0}, {0, 0, 8}};
    for (size_t i = 0; i < 3; i++) {
        for (size_t k = 0; k < 3; k++) {
            Put32(&piece, 0x20 + i * 16 + k * 4, Float(places[i][k]));
        }
        Put32(&piece, 0x2C + i * 16, i < 2 ? 0x8000 : 1);
        Put32(&piece, 0x50 + i * 4, i == 1 ? 0x7F : 0x8100); // to the right, or up
    }
    const Bytes bending = MakeModel({{"a", 0, Words({0, 0, 0, Pair(1, -1), 0, 0, 0, Pair(-1, 0)}), {piece}}});
    CHECK(Files::ReadMesh(Data(bending).subspan(0x20), &mesh, &error));
    const Files::Triangles bent = Files::UnpackTriangles(Data(bending).subspan(0x20), mesh.pieces[0]);
    CHECK((bent.numbers == std::vector<int>{0, 1, 2}) && bent.corners.size() == 3 && bent.bends.size() == 3);
    for (size_t i = 0; i < 3 && i < bent.bends.size(); i++) {
        const Files::Triangles::Bend& bend = bent.bends[i];
        CHECK(std::equal(places[i], places[i] + 3, bent.corners[i].position));
        CHECK(bend.normal[0] == (i == 1 ? 1.0f : 0.0f) && bend.normal[1] == (i == 1 ? 0.0f : -1.0f));
        CHECK(bend.bones[0] == 1 && bend.bones[1] == 0 && bend.shares[0] == 0.6f && bend.shares[1] == 0.4f);
        CHECK(bend.shares[2] == 0);
    }
    TryDamage(Bytes(data.begin(), data.end()), [](Data damaged) {
        Files::Model::Mesh result;
        std::string reason;
        if (Files::ReadMesh(damaged, &result, &reason)) {
            for (const Files::Model::Piece& piece : result.pieces) {
                Files::UnpackTriangles(damaged, piece);
            }
        }
    });
}

static void TestMotions() {
    const Bytes good = MakeMotion();
    Files::Motion motion;
    std::string error;
    CHECK(Files::ReadMotion(good, &motion, &error));
    CHECK(motion.frames == 10 && motion.tracks.size() == 5);
    const std::vector<Files::Motion::Track> expected = {
        {-1, 0, Files::Motion::kConstant, 1, 2.5f, 0},    {-1, 2, Files::Motion::kByteCurve, 3, 0, 0x50},
        {0, 3, Files::Motion::kShortCurve, 2, 0, 0x68},   {0, 5, Files::Motion::kFrames, 10, 0, 0x90},
        {100, 8, Files::Motion::kFloatCurve, 2, 0, 0xAC},
    };
    for (size_t i = 0; i < expected.size() && i < motion.tracks.size(); i++) {
        const Files::Motion::Track &track = motion.tracks[i], &other = expected[i];
        CHECK(track.bone == other.bone && track.channel == other.channel && track.kind == other.kind &&
              track.points == other.points && track.value == other.value && track.data == other.data);
    }

    const auto change = [&good](size_t offset, uint32_t value) {
        Bytes data = good;
        Put32(&data, offset, value);
        return Refusal(Files::ReadMotion, data);
    };
    CHECK(change(0, 0) != "" && change(4, Pair(0, 6)) != "" && change(4, Pair(10, 0)) != "");
    CHECK(change(4, Pair(10, 200)) != "");
    // A value for each frame: there's room for 26 before the end.
    CHECK(change(4, Pair(26, 6)) == "" && Mentions(change(4, Pair(27, 6)), "track 3"));
    CHECK(Mentions(change(8, TrackOf(0, 9, 0, 1)), "channel for track 0"));
    CHECK(Mentions(change(8, TrackOf(0, 0, 2, 1)), "kind of track: number 0"));
    CHECK(Mentions(change(8, TrackOf(0, 0, 6, 1)), "kind of track: number 0"));
    CHECK(Mentions(change(8, 0xFFFFFF7F), "track 0")); // the mark can only be the last
    CHECK(Mentions(change(8 + 12, TrackOf(-1, 2, 1, 0)), "track 1"));
    CHECK(Mentions(change(8 + 12, TrackOf(-1, 2, 1, 60)), "track 1"));
    CHECK(Mentions(change(8 + 12 + 8, 0x51), "track 1"));
    CHECK(Mentions(Refusal(Files::ReadMotion, Bytes(good.begin(), good.end() - 1)), "track 4"));
    // Without the mark, the last track is one like the others.
    CHECK(change(8 + 5 * 12, TrackOf(101, 0, 0, 1)) == "");

    TryDamage(good, [&](Data data) {
        if (Files::ReadMotion(data, &motion, &error)) {
            for (const Files::Motion::Track& track : motion.tracks) {
                CHECK(track.data < data.size());
            }
        }
    });
}

int main(int, char**) {
    TestPacks();
    TestTextures();
    TestPixels();
    TestModels();
    TestTriangles();
    TestMotions();
    if (sFailures) {
        std::fprintf(stderr, "%d checks failed\n", sFailures);
    }
    return sFailures ? 1 : 0;
}
