#include "bindings/graphics.h"

#include <SDL3/SDL_log.h>

#include "bindings/system.h"
#include "ps2host/graphics.h"
#include "ps2host/memory.h"
#include "ps2host/time.h"

using Ps2Host::AddressOf;
using Ps2Host::PointerTo;

// The chip's status register. Bit 13 says which field is being shown.
static volatile unsigned long long& Csr() {
    return *static_cast<volatile unsigned long long*>(PointerTo(0x12001000));
}
enum { CSR_FIELD = 1 << 13 };

// The signals that sceGsResetGraph can choose.
enum { OUTPUT_NTSC = 2, OUTPUT_PAL = 3, OUTPUT_480P = 0x50 };

// What sceGsResetGraph was told. The decompilation's code reads it too.
struct GraphicsMode {
    short isInterlaced;
    short output;
    short isFrameMode; // each field has every line of the picture, not every second one
    short version;     // the chip's. The first one shows a picture with other registers
};
static GraphicsMode& Mode() {
    return *static_cast<GraphicsMode*>(PointerTo(0x003F8560));
}

static unsigned int sVblankCount;
static unsigned int sVblankHandler; // its address

unsigned int Ps2_VblankCount(void) {
    return sVblankCount;
}

void func_00395058(void) {
    STAND_IN(func_00395058);
}

int sceGsSyncPath(int mode, int timeout) {
    STAND_IN(sceGsSyncPath, ARG(mode), ARG(timeout));
    return 0;
}

int sceGsResetGraph(short mode, short inter, short omode, short ffmode) {
    // Mode 1 only empties the chip's queue, which is always empty here.
    if (mode == 0 || mode == 5) {
        Mode() = {inter, omode, ffmode != 0, 0};
        Ps2Host::SetVideoMode(omode == OUTPUT_PAL ? Ps2Host::kPal : Ps2Host::kNtsc);
    }
    return 0;
}

/* Waits for the next vertical blank. On the PS2 the handler interrupts whatever
 * runs when one happens. Here it runs in this function, once for each vertical
 * blank since the last call. */
int sceGsSyncV(int mode) {
    for (int count = Ps2Host::WaitForVerticalBlank(); count > 0; count--) {
        Csr() = Csr() ^ CSR_FIELD;
        sVblankCount++;
        if (sVblankHandler != 0) {
            reinterpret_cast<int (*)(void)>(Ps2Host_GetFunction(sVblankHandler))();
        }
    }
    return (Csr() & CSR_FIELD) != 0;
}

// The packet's second tag has the size of the image.
int sceGsExecLoadImage(void* lp, void* srcaddr) {
    const auto* packet = static_cast<const unsigned long long*>(lp);
    Ps2Host::SendPacket(packet, 6);
    Ps2Host::SendPacket(srcaddr, static_cast<int>(packet[10] & 0x7FFF));
    return 0;
}

// The packet starts with 16 bytes for VIF1, which only let it go to the chip directly. After them come its tag and
// BITBLTBUF, TRXPOS and TRXREG.
int sceGsExecStoreImage(void* sp, void* dstaddr) {
    const unsigned long long* packet = static_cast<const unsigned long long*>(sp) + 2;
    const auto bitsOf = [](unsigned long long format) {
        switch (format) {
        case 0x00:
        case 0x30:
            return 32;
        case 0x01:
        case 0x31:
            return 24;
        case 0x02:
        case 0x0A:
        case 0x32:
        case 0x3A:
            return 16;
        case 0x13:
        case 0x1B:
            return 8;
        case 0x14:
        case 0x24:
        case 0x2C:
            return 4;
        default:
            return 0;
        }
    };
    const unsigned long long pixels = (packet[6] & 0xFFF) * (packet[6] >> 32 & 0xFFF);
    Ps2Host::SendPacket(packet, 6);
    Ps2Host::ReadImage(dstaddr, static_cast<std::size_t>(pixels * bitsOf(packet[2] >> 24 & 0x3F) / 8));
    return 0;
}

void* sceGsSyncVCallback(void* handler) {
    void* previous = PointerTo(sVblankHandler);
    sVblankHandler = AddressOf(handler);
    return previous;
}

unsigned long long func_00396008(unsigned long long newMask) {
    STAND_IN(func_00396008, ARG(newMask));
    return 0;
}

// The registers that choose what is shown. The first is PMODE, for the second circuit alone.
void sceGsSetDefDispEnv(unsigned long long* env, short psm, short w, short h, short dx, short dy) {
    const GraphicsMode& mode = Mode();
    const bool isDoubled = mode.isInterlaced && mode.isFrameMode;
    int lines = isDoubled ? h * 2 : h;
    int left, top, repeats; // in units of the signal, which has several for each pixel
    if (mode.output == OUTPUT_480P) {
        lines = h;
        repeats = 2;
        left = (0x2D0 - w) / 2 * 2 + 0xE8;
        top = 0x23;
    } else {
        const bool isPal = mode.output == OUTPUT_PAL;
        repeats = (w + 0x9FF) / w;
        left = isPal ? 0x290 : 0x27C;
        top = isPal ? 0x24 : 0x19;
        top *= mode.isInterlaced ? 2 : 1;
    }
    const auto field = [](int value, int bits, int shift) {
        return static_cast<unsigned long long>(value & ((1 << bits) - 1)) << shift;
    };
    env[0] = 0x66;
    env[1] = !mode.isInterlaced ? 2 : isDoubled ? 3 : 1;
    env[2] = field((w + 63) >> 6, 6, 9) | field(psm, 4, 15);
    env[3] = field(left + dx * repeats, 12, 0) | field(top + dy, 11, 12) | field(repeats - 1, 4, 23) |
             field(w * repeats - 1, 12, 32) | field(lines - 1, 11, 44);
    env[4] = 0;
}

void* GetD003F8560_395388(void) {
    return &Mode();
}

void sceGsPutDispEnv(const unsigned long long* env) {
    Ps2Host::WriteDisplayRegister(Ps2Host::kPmode, env[0]);
    Ps2Host::WriteDisplayRegister(Ps2Host::kSmode2, env[1]);
    Ps2Host::WriteDisplayRegister(Ps2Host::kDispFb2, env[2]);
    Ps2Host::WriteDisplayRegister(Ps2Host::kDisplay2, env[3]);
    Ps2Host::WriteDisplayRegister(Ps2Host::kBgColour, env[4]);
}

// Sends the packet that starts here. Its first word has the number of registers it writes.
int sceGsPutDrawEnv(const unsigned long long* packet) {
    Ps2Host::SendPacket(packet, static_cast<int>(packet[0] & 0x7FFF) + 1);
    return 0;
}

// Puts the middle of the area to draw in at these coordinates, or half a line lower. The register after the frame and
// the depth buffer is XYOFFSET, and the next one SCISSOR.
static void SetOffset(unsigned long long* env, int centerX, int centerY, int isHalf) {
    const unsigned long long scissor = env[6];
    const int width = static_cast<int>(scissor >> 16 & 0x7FF) + 1;
    const int height = static_cast<int>(scissor >> 48 & 0x7FF) + 1;
    const int x = (centerX - width / 2) * 16;
    const int y = (centerY - height / 2) * 16 + (isHalf != 0 ? 8 : 0);
    env[4] = static_cast<unsigned int>(x) | static_cast<unsigned long long>(static_cast<unsigned int>(y)) << 32;
}

void sceGsSetHalfOffset(void* draw, short centerx, short centery, short halfoff) {
    SetOffset(static_cast<unsigned long long*>(draw), centerx, centery, halfoff);
}

void func_003960D0(void* a0, short a1, short a2, short a3) {
    SetOffset(static_cast<unsigned long long*>(a0), a1, a2, a3);
}

unsigned long long Tramp_GsGetIMR_3964A0(void) {
    STAND_IN(Tramp_GsGetIMR_3964A0);
    return 0;
}

int func_00397128(int mode) {
    STAND_IN(func_00397128, ARG(mode));
    return 0;
}

void sceDmaSend(sceDmaChan* chan, void* tag) {
    enum : unsigned int { VIF1 = 0x10009000, GIF = 0x1000A000 };
    const unsigned int channel = AddressOf(chan);
    if (channel != VIF1 && channel != GIF) {
        SDL_LogWarn(SDL_LOG_CATEGORY_APPLICATION,
                    "Packets sent to something other than the graphics chip are left out");
        return;
    }
    Ps2Host::SendChain(channel == GIF ? Ps2Host::kGif : Ps2Host::kVif1, AddressOf(tag));
}

int sceDmaSync(volatile sceDmaChan* chan, int mode, int timeout) {
    STAND_IN(sceDmaSync, ARG(chan), ARG(mode), ARG(timeout));
    return 0;
}
