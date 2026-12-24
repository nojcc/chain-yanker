// The picture, in a window.
#ifndef PS2HOST_VIDEO_H
#define PS2HOST_VIDEO_H

namespace Ps2Host {

// Makes OpenWindow and OpenSound work without a display or sound hardware. Call it before them.
void RunHeadless();

// These belong to the thread main runs on, because some systems let no other thread use windows.

// Opens the window. Returns false, after logging why, if that fails.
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

// The same for a picture that the console sends to a television, which fills a screen that is 4 by 3 whatever its width
// and height in pixels are.
void ShowScreen(const unsigned char* pixels, int width, int height);

} // namespace Ps2Host

#endif
