// Shows both pads, runs their motors and plays a tone, to check the library by hand. It uses nothing but the library.
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <vector>

#include "ps2host/audio.h"
#include "ps2host/input.h"
#include "ps2host/time.h"
#include "ps2host/video.h"

using namespace Ps2Host;

namespace {

constexpr int kWidth = 320;
constexpr int kHeight = 240;
constexpr double kPi = 3.14159265358979;

std::vector<unsigned char> pixels(kWidth* kHeight * 4);

void Fill(int left, int top, int width, int height, unsigned color) {
    for (int y = top; y < top + height; y++) {
        for (int x = left; x < left + width; x++) {
            unsigned char* pixel = &pixels[static_cast<size_t>(y * kWidth + x) * 4];
            pixel[0] = static_cast<unsigned char>(color >> 16);
            pixel[1] = static_cast<unsigned char>(color >> 8);
            pixel[2] = static_cast<unsigned char>(color);
            pixel[3] = 255;
        }
    }
}

struct Button {
    int bit;
    int pressure; // -1 if the pad doesn't measure it
    int x;
    int y;
};

// Where each button is on the pad.
constexpr Button kButtons[] = {
    {kPadL2, kPressureL2, 40, 5},
    {kPadR2, kPressureR2, 260, 5},
    {kPadL1, kPressureL1, 40, 20},
    {kPadR1, kPressureR1, 260, 20},
    {kPadUp, kPressureUp, 40, 38},
    {kPadLeft, kPressureLeft, 20, 53},
    {kPadRight, kPressureRight, 60, 53},
    {kPadDown, kPressureDown, 40, 68},
    {kPadTriangle, kPressureTriangle, 260, 38},
    {kPadSquare, kPressureSquare, 240, 53},
    {kPadCircle, kPressureCircle, 280, 53},
    {kPadCross, kPressureCross, 260, 68},
    {kPadSelect, -1, 125, 53},
    {kPadStart, -1, 175, 53},
    {kPadL3, -1, 110, 103},
    {kPadR3, -1, 190, 103},
};

void DrawStick(int left, int top, int x, int y) {
    Fill(left, top, 38, 38, 0x303040);
    Fill(left + x / 8, top + y / 8, 6, 6, 0xFFD050);
}

PadState DrawPad(int port, int top) {
    PadState pad;
    const bool isConnected = ReadPad(port, &pad);
    Fill(0, top, kWidth, 118, isConnected ? 0x181824 : 0x080808);
    if (!isConnected) {
        return pad;
    }
    for (const Button& button : kButtons) {
        const bool isHeld = (pad.buttons & button.bit) != 0;
        Fill(button.x, top + button.y, 18, 12, isHeld ? 0xFFD050 : 0x505060);
        if (isHeld && button.pressure >= 0) {
            Fill(button.x, top + button.y, 18 * pad.pressure[button.pressure] / 255, 3, 0xFF5030);
        }
    }
    DrawStick(104, top + 65, pad.leftX, pad.leftY);
    DrawStick(180, top + 65, pad.rightX, pad.rightY);
    SetPadMotors(port, (pad.buttons & kPadL1) != 0, pad.pressure[kPressureL2]);
    return pad;
}

void MakeTone(short* samples, void*) {
    static double angle;
    for (int i = 0; i < kSoundBlockLength; i++) {
        samples[i * 2] = samples[i * 2 + 1] = static_cast<short>(3000 * std::sin(angle));
        angle = std::fmod(angle + 2 * kPi * 440 / kSoundRate, 2 * kPi);
    }
}

} // namespace

int main(int argc, char** argv) {
    long frames = 0;
    for (int i = 1; i < argc; i++) {
        if (std::strcmp(argv[i], "--headless") == 0) {
            RunHeadless();
        } else if (std::strcmp(argv[i], "--frames") == 0 && i + 1 < argc) {
            frames = std::strtol(argv[++i], nullptr, 10);
        } else {
            std::fprintf(stderr, "usage: %s [--headless] [--frames COUNT]\n", argv[0]);
            return 2;
        }
    }
    if (!OpenWindow("libps2host")) {
        return 1;
    }
    OpenInput();
    OpenSound();
    bool isPlaying = false;
    for (long frame = 1; UpdateWindow(); frame++) {
        const PadState pad = DrawPad(0, 0);
        DrawPad(1, 122);
        const bool isHeld = (pad.buttons & kPadCross) != 0;
        if (isHeld != isPlaying) {
            isPlaying = isHeld;
            SetSoundSource(isPlaying ? MakeTone : nullptr, nullptr);
        }
        ShowImage(pixels.data(), kWidth, kHeight);
        if (frame == frames) {
            break;
        }
        WaitForVerticalBlank();
    }
    CloseSound();
    CloseInput();
    CloseWindow();
    return 0;
}
