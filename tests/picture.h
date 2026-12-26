// The pictures that the game's code draws, for tests to look at.
#ifndef TESTS_PICTURE_H
#define TESTS_PICTURE_H

#include <algorithm>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <vector>

#include "drawing/renderer.h"
#include "made_up_game.h"
#include "ps2host/drawing.h"

extern "C" {
#include "godhand/gsPacket.h"
}

struct Picture {
    int width = 0, height = 0;
    int side = 0;                 // how much of the width is on each side of a picture of 4 by 3
    std::vector<uint32_t> colors; // in rows: red, green and blue, from the lowest byte on

    uint32_t At(int x, int y) const {
        return colors[static_cast<size_t>(y) * static_cast<size_t>(width) + static_cast<size_t>(x)] & 0xFFFFFF;
    }
};

// Reads what the last frame drew. The game shows it at the start of the next one, so this does that first.
inline Picture TakePicture() {
    using namespace Ps2Host::Rendering;
    const Size size = FindSize(GetRenderer().view, D_003C1180, D_003C118C);
    Picture picture = {size.width, size.height, size.side, {}};
    picture.colors.resize(static_cast<size_t>(size.width) * static_cast<size_t>(size.height));
    Ps2Host::ShowPicture();
    CHECK(GetRenderer().Read(picture.colors.data()));
    return picture;
}

// How far apart two colours are: the largest difference of their red, green and blue, which go up to 255.
inline int Distance(uint32_t a, uint32_t b) {
    int most = 0;
    for (int shift = 0; shift < 24; shift += 8) {
        most = std::max(most, std::abs(static_cast<int>(a >> shift & 0xFF) - static_cast<int>(b >> shift & 0xFF)));
    }
    return most;
}

// Whether two renderers have drawn the same. They calculate alike, but not to the last bit, so colours may be one level
// apart. Fewer than one pixel in a thousand may be further apart, where an edge or a place in a texture is rounded to
// the other side.
inline bool IsSame(const std::vector<Picture>& drawn, const std::vector<Picture>& expected) {
    if (drawn.size() != expected.size()) {
        return false;
    }
    int worst = 0;
    size_t most = 0; // in one picture
    bool isSame = true;
    for (size_t i = 0; i < drawn.size(); i++) {
        if (drawn[i].colors.size() != expected[i].colors.size()) {
            return false;
        }
        size_t far = 0;
        for (size_t p = 0; p < drawn[i].colors.size(); p++) {
            const int distance = Distance(drawn[i].colors[p], expected[i].colors[p]);
            worst = std::max(worst, distance);
            far += distance > 1;
        }
        most = std::max(most, far);
        isSame = isSame && far * 1000 < drawn[i].colors.size();
    }
    std::printf("%zu pictures. At most %zu pixels of one are more than a level apart, and none more than %d\n",
                drawn.size(), most, worst);
    return isSame;
}

#endif
