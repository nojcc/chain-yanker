// Draws on the processor. Programs without a window or a graphics card use it, and the other renderer is tested against
// it.
#include <algorithm>
#include <cmath>
#include <unordered_map>
#include <vector>

#include "drawing/renderer.h"
#include "ps2host/video.h"

#ifdef _MSC_VER
#define PIXEL_CODE static __forceinline
#else
#define PIXEL_CODE __attribute__((always_inline)) static inline
#endif

namespace Ps2Host::Rendering {

#include "drawing/pixel.h"

namespace {

// Corners are rounded to this many parts of a pixel, as graphics cards do.
constexpr int kParts = 256;

struct Texture {
    int width, height;
    std::vector<uint> colours;
};

Colour ToColour(uint colour) {
    const auto part = [&](int shift) { return static_cast<float>(colour >> shift & 0xFF) / 255.0f; };
    return {part(0), part(8), part(16), part(24)};
}

uint ToBytes(const Colour& colour) {
    const auto part = [](float value, int shift) { return static_cast<uint>(value * 255.0f + 0.5f) << shift; };
    return part(colour.red, 0) | part(colour.green, 8) | part(colour.blue, 16) | 0xFF000000;
}

// Which pixel of a texture a place in it is, across or down.
int Wrap(int place, int size, bool repeats) {
    if (place >= 0 && place < size) {
        return place;
    }
    return repeats ? (place % size + size) % size : std::clamp(place, 0, size - 1);
}

Colour Mix(const Colour& first, const Colour& second, float share) {
    return {first.red + (second.red - first.red) * share, first.green + (second.green - first.green) * share,
            first.blue + (second.blue - first.blue) * share, first.opacity + (second.opacity - first.opacity) * share};
}

Colour ReadTexture(const Texture& texture, const Style& style, float u, float v) {
    const float shift = style.isSmooth ? -0.5f : TEXTURE_SHIFT;
    u = u * static_cast<float>(texture.width) + shift;
    v = v * static_cast<float>(texture.height) + shift;
    // Not a place that a program could mean, or no number at all.
    constexpr float kLimit = 1 << 24;
    if (!(u > -kLimit && u < kLimit && v > -kLimit && v < kLimit)) {
        return {};
    }
    const int x = static_cast<int>(std::floor(u)), y = static_cast<int>(std::floor(v));
    const auto read = [&](int right, int down) {
        return ToColour(texture.colours[static_cast<std::size_t>(Wrap(y + down, texture.height, style.repeatsDown)) *
                                            static_cast<std::size_t>(texture.width) +
                                        static_cast<std::size_t>(Wrap(x + right, texture.width, style.repeatsAcross))]);
    };
    if (!style.isSmooth) {
        return read(0, 0);
    }
    const float across = u - static_cast<float>(x), down = v - static_cast<float>(y);
    return Mix(Mix(read(0, 0), read(1, 0), across), Mix(read(0, 1), read(1, 1), across), down);
}

// What changes evenly over a triangle.
enum Part { kDepth, kU, kV, kRed, kGreen, kBlue, kOpacity, kPartCount };

struct Point {
    std::int64_t x, y; // in parts of a pixel
    double parts[kPartCount];
};

class ProcessorRenderer : public Renderer {
  public:
    using Renderer::Renderer;

    bool MakeTexture(int number, const uint* colours, int width, int height) override {
        const std::size_t count = static_cast<std::size_t>(width) * static_cast<std::size_t>(height);
        textures[number] = {width, height, {colours, colours + count}};
        return true;
    }
    void FreeTexture(int number) override {
        textures.erase(number);
    }

    void Start(const Size& newSize, uint colour) override {
        size = newSize;
        const std::size_t count = static_cast<std::size_t>(size.width) * static_cast<std::size_t>(size.height);
        picture.assign(count, colour | 0xFF000000);
        depths.assign(count, 0.0f);
    }

    void Draw(const Shape& shape) override;

    void Show() override {
        ShowScreen(reinterpret_cast<const unsigned char*>(picture.data()), size.width, size.height);
    }

    bool Read(uint* colours) override {
        std::copy(picture.begin(), picture.end(), colours);
        return true;
    }

  private:
    void DrawTriangle(const Point& a, const Point& b, const Point& c, const Style& style, const Texture* texture);

    std::unordered_map<int, Texture> textures;
    Size size = {};
    std::vector<uint> picture;
    std::vector<float> depths;
};

void ProcessorRenderer::Draw(const Shape& shape) {
    const Texture* texture = shape.style.texture != 0 ? &textures.at(shape.style.texture) : nullptr;
    Point points[3];
    for (int i = 0; i < shape.count; i++) {
        const Corner& corner = shape.corners[i];
        const double x = static_cast<double>(corner.x) * size.resolution + size.side;
        const double y = static_cast<double>(corner.y) * size.resolution;
        constexpr double kFarthest = 1 << 20;
        if (!(std::abs(x) < kFarthest && std::abs(y) < kFarthest)) {
            return;
        }
        const Colour colour = ToColour(corner.colour);
        points[i % 3] = {std::llround(x * kParts),
                         std::llround(y * kParts),
                         {corner.depth, corner.u, corner.v, colour.red, colour.green, colour.blue, colour.opacity}};
        if (i >= 2) {
            DrawTriangle(points[(i - 2) % 3], points[(i - 1) % 3], points[i % 3], shape.style, texture);
        }
    }
}

// The first whole number that isn't below top / bottom, for a positive bottom.
std::int64_t DivideUp(std::int64_t top, std::int64_t bottom) {
    return top >= 0 ? (top + bottom - 1) / bottom : -(-top / bottom);
}

void ProcessorRenderer::DrawTriangle(const Point& a, const Point& b, const Point& c, const Style& style,
                                     const Texture* texture) {
    const std::int64_t area = (b.x - a.x) * (c.y - a.y) - (c.x - a.x) * (b.y - a.y);
    if (area == 0) {
        return;
    }
    // Clockwise, so that the inside is on the same side of every edge.
    const Point* const points[3] = {&a, area > 0 ? &b : &c, area > 0 ? &c : &b};

    float across[kPartCount], down[kPartCount]; // how much more there is a pixel further
    for (int i = 0; i < kPartCount; i++) {
        const double first = b.parts[i] - a.parts[i], second = c.parts[i] - a.parts[i];
        const double scale = static_cast<double>(kParts) / static_cast<double>(area);
        across[i] = static_cast<float>(
            (first * static_cast<double>(c.y - a.y) - second * static_cast<double>(b.y - a.y)) * scale);
        down[i] = static_cast<float>(
            (second * static_cast<double>(b.x - a.x) - first * static_cast<double>(c.x - a.x)) * scale);
    }

    const bool isTextured = texture != nullptr;
    const uint blend = static_cast<uint>(style.blend), opacityTest = static_cast<uint>(style.opacityTest);
    const uint level = static_cast<uint>(style.opacity);
    const DepthTest depthTest = style.depthTest;
    const int firstColumn = style.keepsSides ? size.side : 0, lastColumn = size.width - firstColumn;
    const auto [top, bottom] = std::minmax({a.y, b.y, c.y});
    const int firstRow = static_cast<int>(std::max<std::int64_t>(DivideUp(top, kParts), 0));
    const int lastRow = static_cast<int>(std::min<std::int64_t>(DivideUp(bottom, kParts), size.height - 1));
    for (int y = firstRow; y <= lastRow; y++) {
        // The columns whose left edge is inside of all three edges. A pixel on an edge belongs to the triangle below it
        // or to its right.
        std::int64_t left = firstColumn, right = lastColumn;
        for (int i = 0; i < 3; i++) {
            const Point &from = *points[i], &to = *points[(i + 1) % 3];
            const std::int64_t width = to.x - from.x, height = to.y - from.y;
            const std::int64_t bias = height < 0 || (height == 0 && width > 0) ? 0 : 1;
            // Inside is where width * (y - from.y) - height * (x - from.x) isn't less than the bias.
            const std::int64_t rest = width * (std::int64_t{y} * kParts - from.y) + height * from.x - bias;
            if (height > 0) {
                right = std::min(right, -DivideUp(-rest, height * kParts) + 1);
            } else if (height < 0) {
                left = std::max(left, DivideUp(-rest, -height * kParts));
            } else if (rest < 0) {
                right = left;
            }
        }
        if (left >= right) {
            continue;
        }
        const double fromX = static_cast<double>(left) - static_cast<double>(a.x) / kParts;
        const double fromY = static_cast<double>(y) - static_cast<double>(a.y) / kParts;
        float start[kPartCount];
        for (int i = 0; i < kPartCount; i++) {
            start[i] = static_cast<float>(a.parts[i] + fromX * across[i] + fromY * down[i]);
        }
        const std::size_t row = static_cast<std::size_t>(y) * static_cast<std::size_t>(size.width);
        uint* const colours = &picture[row + static_cast<std::size_t>(left)];
        float* const oldDepths = &depths[row + static_cast<std::size_t>(left)];
        const int count = static_cast<int>(right - left);
        for (int i = 0; i < count; i++) {
            const auto part = [&](Part which) { return start[which] + across[which] * static_cast<float>(i); };
            const float depth = Limit(part(kDepth));
            if ((depthTest == DepthTest::kNearer && depth <= oldDepths[i]) ||
                (depthTest == DepthTest::kNearerOrSame && depth < oldDepths[i])) {
                continue;
            }
            Colour colour = {part(kRed), part(kGreen), part(kBlue), part(kOpacity)};
            if (isTextured) {
                colour = Multiply(ReadTexture(*texture, style, part(kU), part(kV)), colour);
            }
            if (!PassesOpacityTest(opacityTest, level, colour.opacity)) {
                continue;
            }
            colours[i] = ToBytes(DrawOver(blend, colour, ToColour(colours[i])));
            oldDepths[i] = depth;
        }
    }
}

} // namespace

std::unique_ptr<Renderer> MakeProcessorRenderer(const View& view) {
    return std::make_unique<ProcessorRenderer>(view);
}

} // namespace Ps2Host::Rendering
