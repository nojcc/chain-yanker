/* The console's memory, as one block of 4 GB in which an address on the console is an offset.
 *
 * With it, a program can keep the 4-byte pointers that its data and its code were made for. The block is always at the
 * same place, so an address that is known when the program is built becomes a constant.
 *
 * Only the parts that the console has can be used, and those that a program adds. Anything else stops the program, as a
 * wild pointer would on the host:
 *
 *   main memory     32 MB, or more if the program asks for it, without the first one, which belongs to the console's
 *                   system
 *   0x20000000 on   main memory again. On the console, this way and the next go around the processor's cache
 *   0x30000000 on   main memory again
 *   0x70000000 on   the 16 KB of the scratchpad
 *
 * This header can be used from C too. */
#ifndef PS2HOST_MEMORY_H
#define PS2HOST_MEMORY_H

/* Where the block is. The library and everything that uses this header need the same value. */
#ifndef PS2HOST_MEMORY
#define PS2HOST_MEMORY 0x200000000000ull
#endif

#ifdef __cplusplus
extern "C" {
#endif

/* Any function. It has to be converted to its own type before it's called. */
typedef void (*Ps2HostFunction)(void);

/* The function at an address, as Ps2Host::AddFunction set it. If there is none, that's logged the first time and
 * recorded as a call to a stand-in (see ps2host/record.h). What it returns then does nothing, and gives 0 to a caller
 * that expects a whole number. */
Ps2HostFunction Ps2Host_GetFunction(unsigned int address);

/* Room for variables on the calling thread's stack. */
typedef struct Ps2HostFrame {
    unsigned int address;
    unsigned int end;
} Ps2HostFrame;

/* Takes room on the stack, at a multiple of 16. What is in it isn't cleared. Frames have to be left in the opposite
 * order. The program is stopped if there's no room, or if the thread has no stack yet (see Ps2Host::SetStack). A frame
 * can have guards for AddressSanitizer, which leaving it takes away. */
Ps2HostFrame Ps2Host_EnterFrame(unsigned int size);
void Ps2Host_LeaveFrame(const Ps2HostFrame* frame);

#ifdef __cplusplus
}

namespace Ps2Host {

// Makes the block, with the console's memory in it, which starts as zeros. A program that needs more room than the
// console has can ask for more main memory, up to 256 MB in whole megabytes. Returns false, after logging why, if it
// can't. Once it's open, this does nothing.
bool OpenMemory(unsigned int mainSize = 32 << 20);

// Lets the program use another part of the block, which starts as zeros. It gets whole pages, which can be 16 KB, so
// there may be more than it asked for. The DMA controller can only reach the first 256 MB of the block. Returns false,
// after logging why, if that isn't possible. Adding the same part again keeps what is in it.
bool AddMemory(unsigned int address, unsigned int size);

// Whether everything from an address on can be used.
bool HasMemory(unsigned int address, unsigned int size);

// The address of something in the block, or 0 for null. A pointer to anywhere else stops the program.
unsigned int AddressOf(const volatile void* pointer);

// What is at an address, or null for 0. It doesn't have to be somewhere that can be used.
inline void* PointerTo(unsigned int address) {
    return address != 0 ? reinterpret_cast<void*>(PS2HOST_MEMORY + address) : nullptr;
}

// Puts a function at an address, which has to be a multiple of 4. That doesn't change what is in memory there. Returns
// false if there's another one already.
bool AddFunction(unsigned int address, Ps2HostFunction function);

// Gives the calling thread a stack in the block, empty, for Ps2Host_EnterFrame. The host's own stack stays in use for
// everything else.
void SetStack(unsigned int address, unsigned int size);

// A pointer as the console has it, in 4 bytes. It converts to the host's pointer, and with a cast to one of another
// type. A function that is written in C and returns such a pointer can be declared with this, but not with Pointer:
// some systems return a class in another way if it has a constructor.
template <typename T> struct Address {
    unsigned int address;

    operator T*() const {
        return static_cast<T*>(PointerTo(address));
    }
    template <typename U> explicit operator U*() const {
        return static_cast<U*>(PointerTo(address));
    }
    T* operator->() const {
        return *this;
    }
};

// The same, for variables and parameters. It converts from the host's pointer too.
template <typename T> struct Pointer : Address<T> {
    Pointer() = default;
    Pointer(T* pointer) : Address<T>{AddressOf(pointer)} {
    }
    // From a pointer that the host would convert too, such as to const.
    template <typename U>
        requires requires(U* from, T*& to) { to = from; }
    Pointer(Address<U> other) : Address<T>{other.address} {
    }
};

// The same for a function. Calling it calls the one at the address.
template <typename Result, typename... Arguments> struct Pointer<Result(Arguments...)> {
    unsigned int address;

    explicit operator bool() const {
        return address != 0;
    }
    Result operator()(Arguments... arguments) const {
        return reinterpret_cast<Result (*)(Arguments...)>(Ps2Host_GetFunction(address))(arguments...);
    }
};

// A variable on the calling thread's stack in the block, for as long as this is in scope. It starts as zeros.
template <typename T> class Local {
  public:
    Local() : frame(Ps2Host_EnterFrame(sizeof(T))) {
        for (unsigned int i = 0; i < sizeof(T); i++) {
            static_cast<char*>(PointerTo(frame.address))[i] = 0;
        }
    }
    ~Local() {
        Ps2Host_LeaveFrame(&frame);
    }
    Local(const Local&) = delete;
    Local& operator=(const Local&) = delete;

    T* Get() const {
        return static_cast<T*>(PointerTo(frame.address));
    }
    T& operator*() const {
        return *Get();
    }
    T* operator->() const {
        return Get();
    }

  private:
    Ps2HostFrame frame;
};

} // namespace Ps2Host
#endif

#endif
