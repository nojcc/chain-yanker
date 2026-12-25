/* The pad library, with a DualShock 2 in the first slot of each port that has a
 * pad. Requests finish at once, so none is ever still running. */
#include "bindings/pad.h"

#include <cstring>

#include "ps2host/input.h"

using namespace Ps2Host;

/* What scePadGetState returns. */
enum { STATE_DISCONNECTED = 0, STATE_STABLE = 6, STATE_CLOSED = 0x63 };

/* The two modes a DualShock 2 has, in the order it lists them. */
static const int kModes[] = {4 /* digital */, 7 /* analog */};
enum { MODE_COUNT = 2, MODE_ANALOG = 1 };

/* Bytes scePadRead fills in. */
enum { READ_LENGTH = 32 };

/* The motors by their numbers, and how many bytes scePadSetActDirect takes for them. */
enum { SMALL_MOTOR = 0, BIG_MOTOR = 1, MOTOR_BYTES = 6 };

static struct {
    int open;
    int mode; /* index into kModes */
    int pressure;
    int hasMotors;                    /* whether the next line is set */
    unsigned char motor[MOTOR_BYTES]; /* what each byte is for. Other numbers are for none */
} sPorts[kPadPorts];

static int IsOpen(int port, int slot) {
    return port >= 0 && port < kPadPorts && slot == 0 && sPorts[port].open;
}

/* A pad that was unplugged comes back in digital mode, as on the PS2. */
static int IsConnected(int port, int slot) {
    if (!IsOpen(port, slot)) {
        return 0;
    }
    if (!IsPadConnected(port)) {
        sPorts[port].mode = 0;
        sPorts[port].pressure = 0;
        sPorts[port].hasMotors = 0;
        return 0;
    }
    return 1;
}

int scePadInit(int mode) {
    memset(sPorts, 0, sizeof(sPorts));
    return 1;
}

int scePadPortOpen(int port, int slot, void* data) {
    if (port < 0 || port >= kPadPorts || slot != 0) {
        return 0;
    }
    sPorts[port].open = 1;
    return 1;
}

/* scePadRead. Buttons are sent inverted: a clear bit is a held button. */
int func_00397D20(int port, int slot, unsigned char* data) {
    PadState state;
    int length;
    if (!IsConnected(port, slot) || !ReadPad(port, &state)) {
        return 0;
    }
    length = 4;
    memset(data, 0, READ_LENGTH);
    data[2] = (unsigned char)~state.buttons;
    data[3] = (unsigned char)(~state.buttons >> 8);
    if (sPorts[port].mode == MODE_ANALOG) {
        data[4] = state.rightX;
        data[5] = state.rightY;
        data[6] = state.leftX;
        data[7] = state.leftY;
        length = 8;
        if (sPorts[port].pressure) {
            memcpy(&data[8], state.pressure, kPressureCount);
            length += kPressureCount;
        }
    }
    /* The mode, then how many 16-bit words follow these two bytes. */
    data[1] = (unsigned char)(kModes[sPorts[port].mode] << 4 | (length - 2) / 2);
    return READ_LENGTH;
}

int scePadGetState(int port, int slot) {
    if (!IsOpen(port, slot)) {
        return STATE_CLOSED;
    }
    return IsConnected(port, slot) ? STATE_STABLE : STATE_DISCONNECTED;
}

int scePadGetReqState(int port, int slot) {
    return 0;
}

int scePadInfoMode(int port, int slot, int term, int offs) {
    if (!IsConnected(port, slot)) {
        return 0;
    }
    switch (term) {
    case 1: /* the current mode */
    case 2: /* the current mode's extended number, which is the same here */
        return kModes[sPorts[port].mode];
    case 3: /* the current mode's position in the list */
        return sPorts[port].mode;
    case 4: /* the list itself, or its length */
        if (offs == -1) {
            return MODE_COUNT;
        }
        return offs >= 0 && offs < MODE_COUNT ? kModes[offs] : 0;
    }
    return 0;
}

int scePadSetMainMode(int port, int slot, int offs, int lock) {
    if (!IsConnected(port, slot) || offs < 0 || offs >= MODE_COUNT) {
        return 0;
    }
    sPorts[port].mode = offs;
    sPorts[port].pressure = 0;
    return 1;
}

/* Only the lowest bit counts for the small motor, which can't go slower. */
int scePadSetActDirect(int port, int slot, const unsigned char* data) {
    int i, small = 0, big = 0;
    if (!IsConnected(port, slot)) {
        return 0;
    }
    for (i = 0; sPorts[port].hasMotors && i < MOTOR_BYTES; i++) {
        if (sPorts[port].motor[i] == SMALL_MOTOR) {
            small = data[i] & 1;
        } else if (sPorts[port].motor[i] == BIG_MOTOR) {
            big = data[i];
        }
    }
    SetPadMotors(port, small != 0, (unsigned char)big);
    return 1;
}

int scePadSetActAlign(int port, int slot, const unsigned char* align) {
    if (!IsConnected(port, slot)) {
        return 0;
    }
    memcpy(sPorts[port].motor, align, MOTOR_BYTES);
    sPorts[port].hasMotors = 1;
    return 1;
}

int scePadInfoPressMode(int port, int slot) {
    return IsConnected(port, slot);
}

int scePadEnterPressMode(int port, int slot) {
    if (!IsConnected(port, slot)) {
        return 0;
    }
    sPorts[port].pressure = 1;
    return 1;
}
