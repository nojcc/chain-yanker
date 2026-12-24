/* The game's images, which are TIM2 files. docs/images.md describes them. */
#ifndef GAME_IMAGE_H
#define GAME_IMAGE_H

#include <stddef.h>

#ifdef __cplusplus
#include <vector>

namespace Game {

struct Image {
    int width;
    int height;
    std::vector<unsigned char> pixels; // red, green, blue and opacity, from the top left along the rows
};

// Reads the first picture of a TIM2 file. Returns null, or what's wrong with the file.
const char* DecodeImage(const unsigned char* data, size_t size, Image* image);

} // namespace Game

extern "C" {
#endif

/* Shows the first picture of a TIM2 file in the window. Returns 0, after logging
 * why, if it can't. */
int Game_ShowImage(const void* data, size_t size);

#ifdef __cplusplus
}
#endif

#endif
