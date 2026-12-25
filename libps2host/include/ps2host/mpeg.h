// MPEG-2 video, which games use for movies. On the console, the image processor (IPU) decodes it together with a
// library. Here the main processor does, on the thread that asks for a picture.
#ifndef PS2HOST_MPEG_H
#define PS2HOST_MPEG_H

#include <cstddef>

namespace Ps2Host {

struct MpegVideo;

// A decoded picture. Each pixel has its brightness, and each square of four pixels has its colour, as two values.
struct MpegPicture {
    int width;
    int height;
    const unsigned char* brightness; // (Y) as many bytes a row as the picture is wide
    const unsigned char* blue;       // (Cb) half as many bytes a row, and half as many rows
    const unsigned char* red;        // (Cr) the same
    int rate;                        // how many pictures there are in ratePeriod seconds
    int ratePeriod;
};

MpegVideo* OpenMpegVideo();
void CloseMpegVideo(MpegVideo* video);

// Adds data of a video stream (H.262, 4:2:0). It can start and end anywhere in the stream.
void AddMpegData(MpegVideo* video, const void* data, std::size_t size);

// Says that all the data has been added. Until then the last pictures aren't returned, because others could still be
// shown before them.
void EndMpegVideo(MpegVideo* video);

// Decodes the next picture in the order that they are shown. Returns false if that takes more data, or if there are no
// more pictures. What the picture points to changes with the next call. Damaged data gives damaged pictures, and is
// logged.
bool GetMpegPicture(MpegVideo* video, MpegPicture* picture);

// Converts a block of 16 by 16 pixels, by its place in the picture, which starts at 0 and counts blocks. It gives 256
// pixels of 32 bits in the console's format, row by row, as the image processor does. They're opaque, which is 0x80 on
// the console. Beyond the picture's edge, its last row and column are repeated.
void ConvertMpegBlock(const MpegPicture& picture, int column, int row, unsigned int* pixels);

} // namespace Ps2Host

#endif
