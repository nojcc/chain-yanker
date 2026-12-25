// Checks the video decoder on made-up video, against pictures that are worked out from the standard's formulas.
#include "ps2host/mpeg.h"

#include <cstdint>
#include <random>
#include <vector>

#include "made_up_video.h"
#include "test.h"

using namespace Ps2Host;
using namespace MadeUp;

using Random = std::mt19937;

static int Pick(Random& random, int low, int high) {
    return low + static_cast<int>(random() % static_cast<unsigned>(high - low + 1));
}

static bool Chance(Random& random, int percent) {
    return Pick(random, 1, 100) <= percent;
}

// A vector from this macroblock that stays inside the picture.
static Vector PickVector(Random& random, const VideoFormat& format, int column, int row, int range) {
    const int limit = 8 << range;
    const auto pick = [&](int place, int count) {
        return Pick(random, std::max(-limit, -32 * place), std::min(limit - 1, 32 * (count - 1 - place)));
    };
    return {pick(column, format.Columns()), pick(row, format.Rows())};
}

// Whether a macroblock can have the same vectors as the one on its left, and stay inside the picture.
static bool CanRepeat(const Macroblock& left, const VideoFormat& format, int column) {
    const auto isInside = [&](const std::optional<Vector>& vector) {
        return !vector || column * 32 + vector->x <= (format.Columns() - 1) * 32;
    };
    return !left.isIntra && isInside(left.forward) && isInside(left.backward);
}

static void PickBlock(Random& random, bool isIntra, int precision, Block* block) {
    const int count = Chance(random, 30) ? 0 : Pick(random, 1, 8);
    for (int i = 0; i < count; i++) {
        // Mostly the first ones and small, as in real video.
        const int row = Pick(random, 0, Pick(random, 0, 7)), column = Pick(random, 0, Pick(random, 0, 7));
        const int most = Chance(random, 80) ? 3 : 12;
        (*block)[row * 8 + column] = Pick(random, -most, most);
    }
    if (isIntra) {
        (*block)[0] = Pick(random, 40 << (precision - 8), 215 << (precision - 8));
    }
}

static Picture PickPicture(Random& random, const VideoFormat& format, PictureType type) {
    Picture picture;
    picture.type = type;
    picture.range[0] = Pick(random, 1, 4);
    picture.range[1] = Pick(random, 1, 4);
    if (Chance(random, 50)) {
        picture.sliceStarts.push_back(Pick(random, 1, std::min(format.Columns(), 8) - 1));
    }
    int scale = 4;
    for (int row = 0; row < format.Rows(); row++) {
        for (int column = 0; column < format.Columns(); column++) {
            // The writer skips a macroblock that has no coefficients, if it doesn't move (in a predicted picture) or
            // moves as the one on its left.
            if (column > 0 && Chance(random, 30) &&
                (type == kPredicted ||
                 (type == kBidirectional && CanRepeat(picture.macroblocks.back(), format, column)))) {
                Macroblock skipped;
                skipped.forward = type == kPredicted ? Vector() : picture.macroblocks.back().forward;
                skipped.backward = picture.macroblocks.back().backward;
                picture.macroblocks.push_back(skipped);
                continue;
            }
            Macroblock macroblock;
            macroblock.isIntra = type == kIntra || Chance(random, 15);
            if (!macroblock.isIntra) {
                const int way = type == kPredicted ? 1 : Pick(random, 1, 3);
                if (way & 1) {
                    macroblock.forward =
                        Chance(random, 25) ? Vector() : PickVector(random, format, column, row, picture.range[0]);
                }
                if (way & 2) {
                    macroblock.backward = PickVector(random, format, column, row, picture.range[1]);
                }
            }
            scale = Chance(random, 30) ? Pick(random, 1, 10) : scale;
            macroblock.scale = scale;
            for (Block& block : macroblock.blocks) {
                PickBlock(random, macroblock.isIntra, format.precision, &block);
            }
            picture.macroblocks.push_back(macroblock);
        }
    }
    return picture;
}

struct Video {
    VideoFormat format;
    std::vector<Picture> pictures; // in the order of the stream
    std::vector<int> shown;        // where each one is in the order that they're shown
    std::vector<unsigned char> bytes;
};

// Groups of an intra picture, and predicted ones with others between them, as in most movies.
static Video MakeVideo(const VideoFormat& format, int groups, unsigned seed) {
    Random random(seed);
    Video video = {format, {}, {}, {}};
    VideoWriter writer(format);
    int first = 0; // the number of the group's first picture
    const auto add = [&](PictureType type, int place) {
        video.pictures.push_back(PickPicture(random, format, type));
        video.pictures.back().place = place;
        video.shown.push_back(first + place);
        writer.Write(video.pictures.back());
    };
    for (int group = 0; group < groups; group++) {
        if (group > 0) {
            writer.Header();
        }
        // In all but the first group, two are shown before the intra picture.
        const int start = group == 0 ? 0 : 2;
        add(kIntra, start);
        for (int place = 0; place < start; place++) {
            add(kBidirectional, place);
        }
        int last = start;
        for (int i = 0; i < 3; i++) {
            const int next = last + Pick(random, 1, 3);
            add(kPredicted, next);
            for (int place = last + 1; place < next; place++) {
                add(kBidirectional, place);
            }
            last = next;
        }
        first += last + 1;
    }
    writer.End();
    video.bytes = writer.bytes;
    return video;
}

static Planes Copy(const MpegPicture& picture) {
    const size_t size = static_cast<size_t>(picture.width) * picture.height;
    CHECK(picture.rate == 30000 && picture.ratePeriod == 1001);
    return {picture.width,
            picture.height,
            {{picture.brightness, picture.brightness + size},
             {picture.blue, picture.blue + size / 4},
             {picture.red, picture.red + size / 4}}};
}

// Gives the decoder pieces of these sizes, one after the other, and takes every picture as soon as it's there.
template <typename PickSize> static std::vector<Planes> Decode(const std::vector<unsigned char>& bytes, PickSize pick) {
    std::vector<Planes> pictures;
    MpegVideo* video = OpenMpegVideo();
    MpegPicture picture;
    for (size_t at = 0; at < bytes.size();) {
        const size_t size = std::min(bytes.size() - at, static_cast<size_t>(pick()));
        AddMpegData(video, &bytes[at], size);
        at += size;
        while (GetMpegPicture(video, &picture)) {
            pictures.push_back(Copy(picture));
        }
    }
    EndMpegVideo(video);
    while (GetMpegPicture(video, &picture)) {
        pictures.push_back(Copy(picture));
    }
    CHECK(!GetMpegPicture(video, &picture));
    CloseMpegVideo(video);
    return pictures;
}

static std::vector<Planes> Decode(const std::vector<unsigned char>& bytes) {
    return Decode(bytes, [&] { return bytes.size(); });
}

// Each picture has to be what the formulas make of the decoded ones that it's predicted from. The standard lets a
// decoder round a block's pixels differently by 1.
static void CheckVideo(const Video& video) {
    const std::vector<Planes> decoded = Decode(video.bytes);
    CHECK(decoded.size() == video.pictures.size());
    const Planes *before = nullptr, *after = nullptr;
    int pixels = 0, others = 0;
    for (size_t i = 0; i < video.pictures.size(); i++) {
        const Picture& picture = video.pictures[i];
        const Planes& result = decoded[video.shown[i]];
        if (picture.type != kBidirectional) {
            before = after;
            after = &result;
        }
        const Planes expected = Reconstruct(video.format, picture, before, after);
        CHECK(result.width == expected.width && result.height == expected.height);
        for (int plane = 0; plane < 3; plane++) {
            CHECK(result.planes[plane].size() == expected.planes[plane].size());
            for (size_t j = 0; j < expected.planes[plane].size(); j++) {
                const int difference = std::abs(result.planes[plane][j] - expected.planes[plane][j]);
                CHECK(difference <= 1);
                others += difference;
                pixels++;
            }
        }
    }
    CHECK(others < pixels / 100);
}

static void TestPictures() {
    VideoFormat format = {128, 96};
    CheckVideo(MakeVideo(format, 3, 1));
    // The settings of many movies: the second tables, and matrices of its own.
    format.precision = 10;
    format.hasSecondCodes = true;
    format.hasSecondScales = true;
    for (int i = 0; i < 64; i++) {
        format.intraMatrix[i] = 8 + (i % 8 + i / 8) * 3;
        format.matrix[i] = 16 + (i % 8 + i / 8);
    }
    CheckVideo(MakeVideo(format, 3, 2));
    format.precision = 9;
    format.hasSecondScales = false;
    CheckVideo(MakeVideo(format, 2, 3));
}

static bool IsSame(const std::vector<Planes>& a, const std::vector<Planes>& b) {
    return a.size() == b.size() && std::equal(a.begin(), a.end(), b.begin(), [](const Planes& x, const Planes& y) {
               return std::equal(std::begin(x.planes), std::end(x.planes), std::begin(y.planes));
           });
}

static void TestPieces() {
    const Video video = MakeVideo({64, 48}, 2, 4);
    const std::vector<Planes> whole = Decode(video.bytes);
    CHECK(whole.size() == video.pictures.size());
    CHECK(IsSame(whole, Decode(video.bytes, [] { return 1; })));
    Random random(5);
    CHECK(IsSame(whole, Decode(video.bytes, [&] { return Pick(random, 0, 700); })));

    // What comes before the first header is left out, and so is an end without a picture.
    std::vector<unsigned char> longer = {1, 2, 3, 0, 0, 1, 5, 9, 9, 9, 0, 0};
    longer.insert(longer.end(), video.bytes.begin(), video.bytes.end());
    longer.insert(longer.end(), {0, 0, 0, 0, 0, 1});
    CHECK(IsSame(whole, Decode(longer)));
    CHECK(Decode({}).empty());
    CHECK(Decode({0, 0, 1}).empty());

    // The last ones are held back until the end is known, because others could still be shown before them.
    MpegVideo* open = OpenMpegVideo();
    AddMpegData(open, video.bytes.data(), video.bytes.size());
    MpegPicture picture;
    size_t count = 0;
    while (GetMpegPicture(open, &picture)) {
        count++;
    }
    CHECK(count > 0 && count < whole.size());
    EndMpegVideo(open);
    while (GetMpegPicture(open, &picture)) {
        count++;
    }
    CHECK(count == whole.size());
    CloseMpegVideo(open);
}

// A picture with one colour for each macroblock.
static Picture MakeFlat(const VideoFormat& format, int seed) {
    Picture picture;
    for (int i = 0; i < format.Columns() * format.Rows(); i++) {
        Macroblock macroblock;
        macroblock.isIntra = true;
        for (int block = 0; block < 6; block++) {
            macroblock.blocks[block][0] = 30 + (i * 37 + seed * 11 + std::max(block, 3) * 23) % 200;
        }
        picture.macroblocks.push_back(macroblock);
    }
    return picture;
}

static void TestSizes() {
    // Two sizes in one stream. The second one isn't a multiple of a macroblock's.
    std::vector<unsigned char> bytes;
    std::vector<Planes> expected;
    for (const VideoFormat& format : {VideoFormat{96, 64}, VideoFormat{54, 38}, VideoFormat{16, 16}}) {
        VideoWriter writer(format);
        for (int i = 0; i < 4; i++) {
            const Picture picture = MakeFlat(format, i);
            writer.Write(picture);
            const Planes full = Reconstruct(format, picture, nullptr, nullptr);
            Planes cut = {format.width, format.height, {}};
            for (int plane = 0; plane < 3; plane++) {
                const int part = plane == 0 ? 1 : 2;
                for (int y = 0; y < format.height / part; y++) {
                    const auto row = full.planes[plane].begin() + y * full.width / part;
                    cut.planes[plane].insert(cut.planes[plane].end(), row, row + format.width / part);
                }
            }
            expected.push_back(cut);
        }
        bytes.insert(bytes.end(), writer.bytes.begin(), writer.bytes.end());
    }
    // Flat blocks leave nothing to round.
    CHECK(IsSame(expected, Decode(bytes)));

    // One that is too small, and one that can't have a value of colour for each four pixels.
    for (const VideoFormat& format : {VideoFormat{8, 64}, VideoFormat{65, 64}}) {
        VideoWriter writer(format);
        writer.Write(MakeFlat(format, 0));
        writer.End();
        CHECK(Decode(writer.bytes).empty());
    }
}

static void TestColours() {
    // The colours of a test picture, with full brightness and saturation, from their usual values.
    struct {
        unsigned char brightness, blue, red;
        int colour[3];
    } constexpr kColours[] = {
        {16, 128, 128, {0, 0, 0}},        {235, 128, 128, {255, 255, 255}}, {81, 90, 240, {255, 0, 0}},
        {145, 54, 34, {0, 255, 0}},       {41, 240, 110, {0, 0, 255}},      {210, 16, 146, {255, 255, 0}},
        {126, 128, 128, {128, 128, 128}}, {0, 128, 128, {0, 0, 0}},         {255, 128, 128, {255, 255, 255}},
    };
    for (const auto& each : kColours) {
        const std::vector<unsigned char> brightness(256, each.brightness), blue(64, each.blue), red(64, each.red);
        unsigned int pixels[256];
        ConvertMpegBlock({16, 16, brightness.data(), blue.data(), red.data(), 30, 1}, 0, 0, pixels);
        for (const unsigned int pixel : pixels) {
            CHECK(pixel >> 24 == 0x80);
            for (int i = 0; i < 3; i++) {
                CHECK(std::abs(static_cast<int>(pixel >> (8 * i) & 0xFF) - each.colour[i]) <= 1);
            }
        }
    }

    // Every value, against the formula: brightness has a range of 219, and colour of 224.
    std::vector<unsigned char> brightness(256), blue(64), red(64);
    for (int i = 0; i < 256; i++) {
        brightness[i] = static_cast<unsigned char>(i);
    }
    for (int i = 0; i < 256 * 256; i += 7) {
        std::fill(blue.begin(), blue.end(), static_cast<unsigned char>(i));
        std::fill(red.begin(), red.end(), static_cast<unsigned char>(i >> 8));
        unsigned int pixels[256];
        ConvertMpegBlock({16, 16, brightness.data(), blue.data(), red.data(), 30, 1}, 0, 0, pixels);
        const double b = ((i & 0xFF) - 128) / 224.0, r = ((i >> 8) - 128) / 224.0;
        for (int j = 0; j < 256; j++) {
            const double y = (j - 16) / 219.0;
            const double colour[] = {y + 1.402 * r, y - (0.299 * 1.402 * r + 0.114 * 1.772 * b) / 0.587, y + 1.772 * b};
            for (int k = 0; k < 3; k++) {
                const double expected = std::clamp(colour[k] * 255, 0.0, 255.0);
                CHECK(std::abs(static_cast<int>(pixels[j] >> (8 * k) & 0xFF) - expected) < 0.51);
            }
        }
    }

    // The places of blocks and pixels, and the edges. Each pixel has its own brightness, and each four have one colour.
    constexpr int kWidth = 40, kHeight = 20;
    brightness.resize(kWidth * kHeight);
    blue.assign(kWidth * kHeight / 4, 128);
    red.assign(kWidth * kHeight / 4, 128);
    const auto gray = [](int x, int y) { return 16 + (x * 5 + y * 3) % 219; };
    for (int i = 0; i < kWidth * kHeight; i++) {
        brightness[i] = static_cast<unsigned char>(gray(i % kWidth, i / kWidth));
    }
    red[5 * (kWidth / 2) + 17] = 200; // at 34, 10
    for (int row = 0; row < 2; row++) {
        for (int column = 0; column < 3; column++) {
            unsigned int pixels[256];
            ConvertMpegBlock({kWidth, kHeight, brightness.data(), blue.data(), red.data(), 30, 1}, column, row, pixels);
            for (int i = 0; i < 256; i++) {
                const int x = std::min(column * 16 + i % 16, kWidth - 1), y = std::min(row * 16 + i / 16, kHeight - 1);
                const double value = (gray(x, y) - 16) * 255 / 219.0;
                CHECK(std::abs(static_cast<int>(pixels[i] >> 16 & 0xFF) - value) < 0.51);
                CHECK(((pixels[i] & 0xFF) == (pixels[i] >> 16 & 0xFF)) != (x / 2 == 17 && y / 2 == 5));
            }
        }
    }
}

static void TestBroken() {
    const Video video = MakeVideo({64, 48}, 3, 6);
    Random random(7);
    // Whatever the data is, decoding ends, without more pictures than there were.
    for (int i = 0; i < 60; i++) {
        std::vector<unsigned char> bytes = video.bytes;
        for (int change = Pick(random, 1, 40); change > 0; change--) {
            bytes[Pick(random, 0, static_cast<int>(bytes.size()) - 1)] = static_cast<unsigned char>(random());
        }
        if (Chance(random, 30)) {
            bytes.resize(bytes.size() / 2);
        }
        CHECK(Decode(bytes, [&] { return Pick(random, 1, 5000); }).size() < 1000);
    }
}

int main(int argc, char** argv) {
    return RunCase({{"pictures", TestPictures},
                    {"pieces", TestPieces},
                    {"sizes", TestSizes},
                    {"colours", TestColours},
                    {"broken", TestBroken}},
                   argc, argv);
}
