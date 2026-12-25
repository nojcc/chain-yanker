// The state of two DualShock 2 pads, from the host's keyboard and gamepads. UpdateWindow collects what they do and
// drives their motors; the functions here may be called on any thread, except OpenInput and CloseInput.
#ifndef PS2HOST_INPUT_H
#define PS2HOST_INPUT_H

namespace Ps2Host {

// Starts listening to gamepads. Call it on the thread main runs on, after OpenWindow. Returns false, after logging why,
// if that fails. The keyboard works regardless.
bool OpenInput();
void CloseInput();

// Logs gamepads as they come and go, and every change to a pad.
void LogInput(bool log);

// Bits of PadState.buttons, in the order the DualShock 2 sends them.
enum PadBit {
    kPadSelect = 0x0001,
    kPadL3 = 0x0002,
    kPadR3 = 0x0004,
    kPadStart = 0x0008,
    kPadUp = 0x0010,
    kPadRight = 0x0020,
    kPadDown = 0x0040,
    kPadLeft = 0x0080,
    kPadL2 = 0x0100,
    kPadR2 = 0x0200,
    kPadL1 = 0x0400,
    kPadR1 = 0x0800,
    kPadTriangle = 0x1000,
    kPadCircle = 0x2000,
    kPadCross = 0x4000,
    kPadSquare = 0x8000
};

// Indexes into PadState.pressure, in the order the DualShock 2 sends them.
enum PadPressure {
    kPressureRight,
    kPressureLeft,
    kPressureUp,
    kPressureDown,
    kPressureTriangle,
    kPressureCircle,
    kPressureCross,
    kPressureSquare,
    kPressureL1,
    kPressureR1,
    kPressureL2,
    kPressureR2,
    kPressureCount
};

const int kPadPorts = 2;
const int kStickCentre = 0x80;

struct PadState {
    unsigned short buttons; // a set bit is a held button
    unsigned char rightX;   // 0 is left or up, 0xFF is right or down
    unsigned char rightY;
    unsigned char leftX;
    unsigned char leftY;
    unsigned char pressure[kPressureCount]; // 0 is released, 0xFF is fully pressed
};

// Whether a port has a pad. The keyboard is always in the first one.
bool IsPadConnected(int port);

// Reads a port's pad. A button that was pressed and let go since the last call counts as held in this one, so no press
// is lost. Returns false, with nothing held, if the port has no pad.
bool ReadPad(int port, PadState* state);

// Sets a pad's two motors, which go on until they're set again or the gamepad is unplugged. The small one is on or off,
// and the big one has a strength up to 0xFF. A keyboard, or a gamepad without motors, does nothing.
void SetPadMotors(int port, bool isSmallOn, unsigned char big);

} // namespace Ps2Host

#endif
