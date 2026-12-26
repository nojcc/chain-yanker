// The picture, in a window.
#ifndef PS2HOST_VIDEO_H
#define PS2HOST_VIDEO_H

namespace Ps2Host {

// How the pictures of ps2host/drawing.h are drawn.
struct VideoSettings {
    // Whether a graphics card draws them. If there is none that can do it, the processor does. RunHeadless has a
    // say in it too.
    bool usesGraphicsCard = true;
    // How many pixels there are for each place in a picture, in both directions, from 1 to 4.
    int resolution = 1;
    // Their shape. One that's wider than 4 by 3 has more on both sides.
    int aspectWidth = 4, aspectHeight = 3;
};

// Call it before OpenWindow. Returns false, and changes nothing, if the resolution isn't one of those, or the shape
// isn't between 4 by 3 and 4 by 1.
bool SetVideo(const VideoSettings& settings);

// Makes OpenWindow and OpenSound work without a display or sound hardware. The processor draws, unless the graphics
// card is asked for here and in the settings, which takes a system with windows. The one it uses is never shown. Call
// this before them.
void RunHeadless(bool usesGraphicsCard = false);

// These belong to the thread main runs on, because some systems let no other thread use windows.

// Opens the window. Returns false, after logging why, if that fails. This and CloseWindow free all textures.
bool OpenWindow(const char* title);

// Closes the window and everything else of SDL's. Call it last.
void CloseWindow();

// Handles what has happened since the last call, input included, and draws the picture if it has changed. Meant to be
// called once a frame. Returns false once the player has asked to quit.
bool UpdateWindow();

// Saves what the window shows as a PNG file. Returns false, after logging why, if that fails.
bool SaveWindowImage(const char* path);

// Any thread may call this. Shows an image in the middle of the window, on black, as large as fits at a whole-number
// scale. An image larger than the window is shrunk to fit. It has 4 bytes a pixel, red, green, blue and opacity, from
// the top left along the rows, and is copied. Null shows nothing.
void ShowImage(const unsigned char* pixels, int width, int height);

// The same for a picture that fills a screen of the shape in the settings, whatever its width and height in pixels are.
void ShowScreen(const unsigned char* pixels, int width, int height);

} // namespace Ps2Host

#endif
