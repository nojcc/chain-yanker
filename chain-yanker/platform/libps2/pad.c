/* The pad library, with a DualShock 2 in the first slot of each port that has a
 * pad. Requests finish at once, so none is ever still running. */
#include "libps2/pad.h"

#include <string.h>

#include "platform/pad.h"

/* What scePadGetState returns. */
enum { STATE_DISCONNECTED = 0, STATE_STABLE = 6, STATE_CLOSED = 0x63 };

/* The two modes a DualShock 2 has, in the order it lists them. */
static const int kModes[] = {4 /* digital */, 7 /* analog */};
enum { MODE_COUNT = 2, MODE_ANALOG = 1 };

/* Bytes scePadRead fills in. */
enum { READ_LENGTH = 32 };

static struct {
    int open;
    int mode; /* index into kModes */
    int pressure;
} sPorts[PAD_PORTS];

static int IsOpen(int port, int slot) {
    return port >= 0 && port < PAD_PORTS && slot == 0 && sPorts[port].open;
}

/* A pad that was unplugged comes back in digital mode, as on the PS2. */
static int GetPad(int port, int slot, PadState* state) {
    if (!IsOpen(port, slot)) {
        return 0;
    }
    if (!Platform_GetPad(port, state)) {
        sPorts[port].mode = 0;
        sPorts[port].pressure = 0;
        return 0;
    }
    return 1;
}

static int IsConnected(int port, int slot) {
    PadState state;
    return GetPad(port, slot, &state);
}

int scePadInit(int mode) {
    STAND_IN(scePadInit);
    memset(sPorts, 0, sizeof(sPorts));
    return 1;
}

int scePadPortOpen(int port, int slot, void* data) {
    STAND_IN(scePadPortOpen);
    if (port < 0 || port >= PAD_PORTS || slot != 0) {
        return 0;
    }
    sPorts[port].open = 1;
    return 1;
}

/* scePadRead. Buttons are sent inverted: a clear bit is a held button. */
int func_00397D20(int port, int slot, unsigned char* data) {
    PadState state;
    int length;

    STAND_IN(func_00397D20);
    if (!GetPad(port, slot, &state)) {
        return 0;
    }
    length = 4;
    memset(data, 0, READ_LENGTH);
    data[2] = (unsigned char)~state.buttons;
    data[3] = (unsigned char)(~state.buttons >> 8);
    if (sPorts[port].mode == MODE_ANALOG) {
        data[4] = state.right_x;
        data[5] = state.right_y;
        data[6] = state.left_x;
        data[7] = state.left_y;
        length = 8;
        if (sPorts[port].pressure) {
            memcpy(&data[8], state.pressure, PAD_PRESSURE_COUNT);
            length += PAD_PRESSURE_COUNT;
        }
    }
    /* The mode, then how many 16-bit words follow these two bytes. */
    data[1] = (unsigned char)(kModes[sPorts[port].mode] << 4 | (length - 2) / 2);
    return READ_LENGTH;
}

int scePadGetState(int port, int slot) {
    STAND_IN(scePadGetState);
    if (!IsOpen(port, slot)) {
        return STATE_CLOSED;
    }
    return IsConnected(port, slot) ? STATE_STABLE : STATE_DISCONNECTED;
}

int scePadGetReqState(int port, int slot) {
    STAND_IN(scePadGetReqState);
    return 0;
}

int scePadInfoMode(int port, int slot, int term, int offs) {
    STAND_IN(scePadInfoMode);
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
    STAND_IN(scePadSetMainMode);
    if (!IsConnected(port, slot) || offs < 0 || offs >= MODE_COUNT) {
        return 0;
    }
    sPorts[port].mode = offs;
    sPorts[port].pressure = 0;
    return 1;
}

/* Vibration isn't connected to the gamepad. */
int scePadSetActDirect(int port, int slot, const unsigned char* data) {
    STAND_IN(scePadSetActDirect);
    return IsConnected(port, slot);
}

int scePadSetActAlign(int port, int slot, const unsigned char* align) {
    STAND_IN(scePadSetActAlign);
    return IsConnected(port, slot);
}

int scePadInfoPressMode(int port, int slot) {
    STAND_IN(scePadInfoPressMode);
    return IsConnected(port, slot);
}

int scePadEnterPressMode(int port, int slot) {
    STAND_IN(scePadEnterPressMode);
    if (!IsConnected(port, slot)) {
        return 0;
    }
    sPorts[port].pressure = 1;
    return 1;
}
