// Writes made-up MPEG-2 video (H.262), and works out from the standard's formulas what its pictures are. The two have
// only the description of a picture in common, so what a decoder makes of the bits has to agree with the formulas.
#ifndef MADE_UP_VIDEO_H
#define MADE_UP_VIDEO_H

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdlib>
#include <optional>
#include <vector>

namespace MadeUp {

struct VideoFormat {
    int width;
    int height;
    int precision = 8;           // how many bits the average of an intra block has, from 8 to 10
    bool hasSecondCodes = false; // intra blocks use the second of the two tables of codes
    bool hasSecondScales = false;
    std::array<int, 64> intraMatrix = {}; // row by row. The standard's own if it's all 0
    std::array<int, 64> matrix = {};

    int Columns() const {
        return (width + 15) / 16;
    }
    int Rows() const {
        return (height + 15) / 16;
    }
};

// A block's coefficients, row by row, before they're scaled. The first one of an intra block is its average.
using Block = std::array<int, 64>;

// In half pixels.
struct Vector {
    int x = 0;
    int y = 0;
    bool operator==(const Vector&) const = default;
};

// 16 by 16 pixels: either intra, or predicted from one or two pictures.
struct Macroblock {
    bool isIntra = false;
    std::optional<Vector> forward;
    std::optional<Vector> backward;
    int scale = 1;                    // from 1 to 31
    std::array<Block, 6> blocks = {}; // four of brightness, then blue and red

    bool HasCoefficients(int block) const {
        return std::any_of(blocks[block].begin(), blocks[block].end(), [](int value) { return value != 0; });
    }
};

enum PictureType { kIntra = 1, kPredicted, kBidirectional };

struct Picture {
    PictureType type = kIntra;
    int place = 0;                      // among the pictures from the last intra one, in the order that they're shown
    int range[2] = {4, 4};              // how long vectors can be, forward and backward: under 8 << range half pixels
    std::vector<int> sliceStarts = {0}; // the columns where each row has a new slice
    std::vector<Macroblock> macroblocks;
};

struct Planes {
    int width = 0;
    int height = 0;
    std::vector<unsigned char> planes[3];
};

inline constexpr int kDefaultIntraMatrix[64] = {
    8,  16, 19, 22, 26, 27, 29, 34, 16, 16, 22, 24, 27, 29, 34, 37, 19, 22, 26, 27, 29, 34,
    34, 38, 22, 22, 26, 27, 29, 34, 37, 40, 22, 26, 27, 29, 32, 35, 40, 48, 26, 27, 29, 32,
    35, 40, 48, 58, 26, 27, 29, 34, 38, 46, 56, 69, 27, 29, 35, 38, 46, 56, 69, 83,
};

// Where each coefficient of the stream goes, in zigzags from the first one.
inline std::array<int, 64> ZigZag() {
    std::array<int, 64> order = {};
    int at = 0;
    for (int sum = 0; sum < 15; sum++) {
        for (int i = 0; i <= sum; i++) {
            const int row = sum % 2 == 0 ? sum - i : i, column = sum - row;
            if (row < 8 && column < 8) {
                order[at++] = row * 8 + column;
            }
        }
    }
    return order;
}

class VideoWriter {
  public:
    std::vector<unsigned char> bytes;

    explicit VideoWriter(const VideoFormat& newFormat) : format(newFormat) {
        Header();
    }

    // A header can be repeated ahead of an intra picture.
    void Header() {
        StartCode(0xB3);
        Put(format.width, 12);
        Put(format.height, 12);
        Put(1, 4);        // square pixels
        Put(4, 4);        // 30000 / 1001 pictures a second
        Put(0x3FFFF, 18); // no limit to the bits a second
        Put(1, 1);
        Put(112, 10); // the size of the decoder's buffer
        Put(0, 1);
        PutMatrix(format.intraMatrix);
        PutMatrix(format.matrix);
        StartCode(0xB5);
        Put(1, 4);
        Put(0x48, 8); // Main Profile, Main Level
        Put(1, 1);    // progressive
        Put(1, 2);    // 4:2:0
        Put(0, 16);
        Put(1, 1);
        Put(0, 16);
    }

    void Write(const Picture& picture) {
        const bool isPredicted = picture.type != kIntra, isBidirectional = picture.type == kBidirectional;
        if (!isPredicted) {
            StartCode(0xB8);
            Put(1 << 14, 27); // no time, and only the bit that is always 1
        }
        StartCode(0x00);
        Put(picture.place, 10);
        Put(picture.type, 3);
        Put(0xFFFF, 16);
        for (int i = 0; i < picture.type - 1; i++) {
            Put(7, 4); // MPEG-1's place for the range
        }
        Put(0, 1);
        StartCode(0xB5);
        Put(8, 4);
        // The ranges that a picture doesn't use are 15, as every encoder writes them.
        Put(isPredicted ? picture.range[0] * 0x11 : 0xFF, 8);
        Put(isBidirectional ? picture.range[1] * 0x11 : 0xFF, 8);
        Put(format.precision - 8, 2);
        Put(3, 2); // a whole picture, not a field
        Put(0, 1);
        Put(1, 1); // only whole pictures are predicted
        Put(0, 1);
        Put(format.hasSecondScales, 1);
        Put(format.hasSecondCodes, 1);
        Put(0, 1); // in zigzags
        Put(0, 1);
        Put(1, 1);
        Put(1, 1); // progressive
        Put(0, 1);
        for (int row = 0; row < format.Rows(); row++) {
            for (size_t i = 0; i < picture.sliceStarts.size(); i++) {
                const int end = i + 1 < picture.sliceStarts.size() ? picture.sliceStarts[i + 1] : format.Columns();
                WriteSlice(picture, row, picture.sliceStarts[i], end);
            }
        }
    }

    void End() {
        StartCode(0xB7);
    }

  private:
    struct Code {
        int run;
        int level;
        const char* bits;
    };

    const VideoFormat format;
    int used = 0; // bits of the last byte

    void PutBit(bool bit) {
        if (used == 0) {
            bytes.push_back(0);
        }
        bytes.back() = static_cast<unsigned char>(bytes.back() | bit << (7 - used));
        used = (used + 1) % 8;
    }

    void Put(int value, int count) {
        for (int i = count - 1; i >= 0; i--) {
            PutBit(value >> i & 1);
        }
    }

    void Put(const char* bits) {
        for (; *bits != '\0'; bits++) {
            PutBit(*bits == '1');
        }
    }

    void StartCode(int code) {
        used = 0;
        bytes.insert(bytes.end(), {0, 0, 1, static_cast<unsigned char>(code)});
    }

    void PutMatrix(const std::array<int, 64>& matrix) {
        Put(matrix[0] != 0, 1);
        for (int i = 0; matrix[0] != 0 && i < 64; i++) {
            Put(matrix[ZigZag()[i]], 8);
        }
    }

    void WriteSlice(const Picture& picture, int row, int start, int end) {
        const Macroblock* line = &picture.macroblocks[row * format.Columns()];
        StartCode(1 + row);
        int scale = line[start].scale;
        Put(scale, 5);
        Put(0, 1);
        int averages[3];
        std::fill_n(averages, 3, 1 << (format.precision - 1));
        Vector last[2];
        int next = start; // the first one that isn't written
        for (int column = start; column < end; column++) {
            const Macroblock& block = line[column];
            int pattern = 0;
            for (int i = 0; i < 6; i++) {
                pattern |= block.HasCoefficients(i) << (5 - i);
            }
            if (column > start && column < end - 1 && column - next < 7 && pattern == 0 && !block.isIntra &&
                (picture.type == kBidirectional
                     ? !line[column - 1].isIntra && block.forward == line[column - 1].forward &&
                           block.backward == line[column - 1].backward
                     : block.forward == Vector())) {
                std::fill_n(averages, 3, 1 << (format.precision - 1));
                if (picture.type == kPredicted) {
                    last[0] = {};
                }
                continue;
            }
            static constexpr const char* kDistances[] = {"1",    "011",   "010",   "0011",
                                                         "0010", "00011", "00010", "0000111"};
            Put(kDistances[next == start ? column : column - next]);
            next = column + 1;

            const bool isCoded = block.isIntra || pattern != 0;
            const bool hasScale = isCoded && block.scale != scale;
            // In a predicted picture, a block without a vector doesn't move.
            const bool isStill =
                picture.type == kPredicted && !block.isIntra && pattern != 0 && block.forward == Vector();
            const bool hasForward = block.forward && !isStill, hasBackward = block.backward.has_value();
            Put(TypeCode(picture.type, block.isIntra, hasForward, hasBackward, isCoded, hasScale));
            if (hasScale) {
                scale = block.scale;
                Put(scale, 5);
            }
            if (hasForward) {
                PutVector(*block.forward, &last[0], picture.range[0]);
            } else if (block.isIntra || isStill) {
                last[0] = {};
            }
            if (hasBackward) {
                PutVector(*block.backward, &last[1], picture.range[1]);
            } else if (block.isIntra) {
                last[1] = {};
            }
            if (!block.isIntra) {
                std::fill_n(averages, 3, 1 << (format.precision - 1));
                if (pattern != 0) {
                    Put(PatternCode(pattern));
                }
            }
            for (int i = 0; i < 6; i++) {
                if (block.isIntra) {
                    PutAverage(block.blocks[i][0], &averages[i < 4 ? 0 : i - 3], i < 4);
                }
                if (block.isIntra || (pattern >> (5 - i) & 1)) {
                    PutCoefficients(block.blocks[i], block.isIntra);
                }
            }
        }
    }

    static const char* TypeCode(PictureType type, bool isIntra, bool forward, bool backward, bool isCoded,
                                bool hasScale) {
        // In each row: without coefficients, with them, and with a new scale too.
        static constexpr const char* kIntraCodes[][3] = {{"", "1", "01"}, {"", "00011", "000001"}};
        static constexpr const char* kPredictedCodes[][3] = {{"", "01", "00001"}, {"001", "1", "00010"}};
        static constexpr const char* kBidirectionalCodes[][3] = {
            {"0010", "0011", "000011"}, {"010", "011", "000010"}, {"10", "11", "00010"}};
        const int kind = isCoded + hasScale;
        if (isIntra) {
            return kIntraCodes[type != kIntra][kind];
        }
        return type == kPredicted ? kPredictedCodes[forward][kind]
                                  : kBidirectionalCodes[forward + 2 * backward - 1][kind];
    }

    static const char* PatternCode(int pattern) {
        static constexpr const char* kCodes[64] = {
            "",       "01011",    "01001",    "001101",    "1101",   "0010111",  "0010011",  "00011111",
            "1100",   "0010110",  "0010010",  "00011110",  "10011",  "00011011", "00010111", "00010011",
            "1011",   "0010101",  "0010001",  "00011101",  "10001",  "00011001", "00010101", "00010001",
            "001111", "00001111", "00001101", "000000011", "01111",  "00001011", "00000111", "000000111",
            "1010",   "0010100",  "0010000",  "00011100",  "001110", "00001110", "00001100", "000000010",
            "10000",  "00011000", "00010100", "00010000",  "01110",  "00001010", "00000110", "000000110",
            "10010",  "00011010", "00010110", "00010010",  "01101",  "00001001", "00000101", "000000101",
            "01100",  "00001000", "00000100", "000000100", "111",    "01010",    "01000",    "001100",
        };
        return kCodes[pattern];
    }

    void PutVector(const Vector& vector, Vector* last, int range) {
        const int differences[] = {vector.x - last->x, vector.y - last->y};
        *last = vector;
        for (int difference : differences) {
            const int unit = 1 << (range - 1);
            difference += difference < -16 * unit ? 32 * unit : difference >= 16 * unit ? -32 * unit : 0;
            static constexpr const char* kLengths[] = {
                "1",          "01",         "001",        "0001",       "000011",    "0000101",
                "0000100",    "0000011",    "000001011",  "000001010",  "000001001", "0000010001",
                "0000010000", "0000001111", "0000001110", "0000001101", "0000001100"};
            const int length = std::abs(difference);
            Put(kLengths[(length + unit - 1) / unit]);
            if (length > 0) {
                Put(difference < 0, 1);
                Put((length - 1) % unit, range - 1);
            }
        }
    }

    void PutAverage(int average, int* last, bool isBrightness) {
        static constexpr const char* kSizes[2][12] = {{"00", "01", "10", "110", "1110", "11110", "111110", "1111110",
                                                       "11111110", "111111110", "1111111110", "1111111111"},
                                                      {"100", "00", "01", "101", "110", "1110", "11110", "111110",
                                                       "1111110", "11111110", "111111110", "111111111"}};
        const int difference = average - *last;
        *last = average;
        int size = 0;
        while (std::abs(difference) >> size != 0) {
            size++;
        }
        Put(kSizes[isBrightness][size]);
        Put(difference < 0 ? difference + (1 << size) - 1 : difference, size);
    }

    void PutCoefficients(const Block& block, bool isIntra) {
        // The shorter codes of both tables, without the sign. The second one has other codes for the first ones.
        static constexpr Code kFirst[] = {
            {0, 1, "11"},          {1, 1, "011"},         {0, 2, "0100"},       {2, 1, "0101"},
            {0, 3, "00101"},       {3, 1, "00111"},       {4, 1, "00110"},      {1, 2, "000110"},
            {5, 1, "000111"},      {6, 1, "000101"},      {7, 1, "000100"},     {0, 4, "0000110"},
            {2, 2, "0000100"},     {8, 1, "0000111"},     {9, 1, "0000101"},    {0, 5, "00100110"},
            {0, 6, "00100001"},    {1, 3, "00100101"},    {3, 2, "00100100"},   {10, 1, "00100111"},
            {11, 1, "00100011"},   {12, 1, "00100010"},   {13, 1, "00100000"},  {0, 7, "0000001010"},
            {1, 4, "0000001100"},  {2, 3, "0000001011"},  {4, 2, "0000001111"}, {5, 2, "0000001001"},
            {14, 1, "0000001110"}, {15, 1, "0000001101"}, {16, 1, "0000001000"}};
        static constexpr Code kSecond[] = {
            {0, 1, "10"},          {1, 1, "010"},       {0, 2, "110"},       {2, 1, "00101"},      {0, 3, "0111"},
            {3, 1, "00111"},       {4, 1, "000110"},    {1, 2, "00110"},     {5, 1, "000111"},     {6, 1, "0000110"},
            {7, 1, "0000100"},     {0, 4, "11100"},     {2, 2, "0000111"},   {8, 1, "0000101"},    {9, 1, "1111000"},
            {0, 5, "11101"},       {0, 6, "000101"},    {1, 3, "1111001"},   {3, 2, "00100110"},   {10, 1, "1111010"},
            {11, 1, "00100001"},   {12, 1, "00100101"}, {13, 1, "00100100"}, {0, 7, "000100"},     {1, 4, "00100111"},
            {2, 3, "11111100"},    {4, 2, "11111101"},  {5, 2, "000000100"}, {14, 1, "000000101"}, {15, 1, "000000111"},
            {16, 1, "0000001101"}, {0, 8, "1111011"},   {0, 9, "1111100"},   {0, 10, "00100011"},  {0, 11, "00100010"},
            {1, 5, "00100000"}};
        const bool isSecond = isIntra && format.hasSecondCodes;
        const Code* codes = isSecond ? kSecond : kFirst;
        const int count = static_cast<int>(isSecond ? std::size(kSecond) : std::size(kFirst));
        const std::array<int, 64> order = ZigZag();
        int run = 0;
        bool isFirst = !isIntra;
        for (int i = isIntra; i < 64; i++) {
            const int value = block[order[i]];
            if (value == 0) {
                run++;
                continue;
            }
            const Code* code = std::find_if(codes, codes + count, [&](const Code& each) {
                return each.run == run && each.level == std::abs(value);
            });
            if (code != codes + count) {
                Put(isFirst && code == codes ? "1" : code->bits);
                Put(value < 0, 1);
            } else {
                Put("000001");
                Put(run, 6);
                Put(value, 12);
            }
            isFirst = false;
            run = 0;
        }
        Put(isSecond ? "0110" : "10");
    }
};

// The number that all coefficients of a macroblock are multiplied by.
inline int GetScale(const VideoFormat& format, int scale) {
    static constexpr int kSecond[] = {0,  1,  2,  3,  4,  5,  6,  7,  8,  10, 12, 14, 16, 18, 20,  22,
                                      24, 28, 32, 36, 40, 44, 48, 52, 56, 64, 72, 80, 88, 96, 104, 112};
    return format.hasSecondScales ? kSecond[scale] : scale * 2;
}

// What a block adds to each of its pixels: its coefficients, scaled and turned into pixels.
inline std::array<int, 64> GetPixels(const VideoFormat& format, const Macroblock& macroblock, const Block& block) {
    int scaled[64], sum = 0;
    for (int i = 0; i < 64; i++) {
        const int value = block[i];
        if (macroblock.isIntra && i == 0) {
            scaled[i] = value << (11 - format.precision);
        } else {
            const std::array<int, 64>& own = macroblock.isIntra ? format.intraMatrix : format.matrix;
            const int weight = own[0] != 0 ? own[i] : macroblock.isIntra ? kDefaultIntraMatrix[i] : 16;
            const int middle = macroblock.isIntra ? 0 : (value > 0) - (value < 0);
            scaled[i] = (2 * value + middle) * weight * GetScale(format, macroblock.scale) / 32;
        }
        scaled[i] = std::clamp(scaled[i], -2048, 2047);
        sum += scaled[i];
    }
    if (sum % 2 == 0) {
        scaled[63] += scaled[63] % 2 != 0 ? -1 : 1;
    }
    static const auto kWaves = [] {
        std::array<std::array<double, 8>, 8> waves;
        for (int place = 0; place < 8; place++) {
            for (int wave = 0; wave < 8; wave++) {
                waves[place][wave] = std::cos((2 * place + 1) * wave * 3.14159265358979323846 / 16) *
                                     (wave == 0 ? std::sqrt(0.5) : 1) / 2;
            }
        }
        return waves;
    }();
    std::array<int, 64> pixels;
    for (int i = 0; i < 64; i++) {
        double pixel = 0;
        for (int j = 0; j < 64; j++) {
            pixel += scaled[j] * kWaves[i / 8][j / 8] * kWaves[i % 8][j % 8];
        }
        pixels[i] = static_cast<int>(std::lround(pixel));
    }
    return pixels;
}

// A pixel between others, by its place in half pixels.
inline int GetHalfPixel(const std::vector<unsigned char>& plane, int width, int x, int y) {
    const unsigned char* pixel = &plane[(y >> 1) * width + (x >> 1)];
    const int right = x & 1, below = (y & 1) * width;
    if (right && below) {
        return (pixel[0] + pixel[1] + pixel[below] + pixel[below + 1] + 2) >> 2;
    }
    return (pixel[0] + pixel[right + below] + 1) >> 1;
}

// Works out a picture from the ones it's predicted from. Its size is a multiple of 16.
inline Planes Reconstruct(const VideoFormat& format, const Picture& picture, const Planes* forward,
                          const Planes* backward) {
    Planes result = {format.Columns() * 16, format.Rows() * 16, {}};
    for (int plane = 0; plane < 3; plane++) {
        result.planes[plane].resize(static_cast<size_t>(result.width) * result.height / (plane == 0 ? 1 : 4));
    }
    for (int i = 0; i < format.Columns() * format.Rows(); i++) {
        const Macroblock& macroblock = picture.macroblocks[i];
        for (int block = 0; block < 6; block++) {
            const int plane = block < 4 ? 0 : block - 3, size = plane == 0 ? 16 : 8;
            const int width = plane == 0 ? result.width : result.width / 2;
            const int left = i % format.Columns() * size + (plane == 0 ? block % 2 * 8 : 0);
            const int top = i / format.Columns() * size + (plane == 0 ? block / 2 * 8 : 0);
            const std::array<int, 64> pixels = GetPixels(format, macroblock, macroblock.blocks[block]);
            const bool isCoded = macroblock.isIntra || macroblock.HasCoefficients(block);
            for (int pixel = 0; pixel < 64; pixel++) {
                const int x = left + pixel % 8, y = top + pixel / 8;
                int sum = 0, count = 0;
                const auto predict = [&](const Planes* from, const std::optional<Vector>& vector) {
                    if (vector) {
                        const int part = plane == 0 ? 1 : 2; // colour has half as many pixels
                        sum += GetHalfPixel(from->planes[plane], width, x * 2 + vector->x / part,
                                            y * 2 + vector->y / part);
                        count++;
                    }
                };
                predict(forward, macroblock.forward);
                predict(backward, macroblock.backward);
                const int predicted = count == 2 ? (sum + 1) >> 1 : sum;
                result.planes[plane][y * width + x] =
                    static_cast<unsigned char>(std::clamp(predicted + (isCoded ? pixels[pixel] : 0), 0, 255));
            }
        }
    }
    return result;
}

} // namespace MadeUp

#endif
