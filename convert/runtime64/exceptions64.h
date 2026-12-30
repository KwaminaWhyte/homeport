// Exceptions of 64-bit programs, shared by exceptions64.cpp (Windows' part, __try and longjmp) and cpp_exceptions64.cpp (throw and catch).
#ifndef CONVERT_EXCEPTIONS64_H
#define CONVERT_EXCEPTIONS64_H

#include "bridge64.h"

enum : uint32_t { NOT_CONTINUABLE = 1, UNWINDING = 2, EXIT_UNWIND = 4, TARGET_UNWIND = 0x20, ANY_UNWIND = 0x66 };
enum : uint32_t { CPP_EXCEPTION = 0xe06d7363u, BAD_ACCESS = 0xc0000005u, GUARD_PAGE = 0x80000001u, STACK_OVERFLOW = 0xc00000fdu, CANNOT_CONTINUE = 0xc0000025u,
                  UNWIND = 0xc0000027u, CONSOLIDATE = 0x80000029u, LONG_JUMP = 0x80000026u };
enum : int { CARRY_ON = 0, KEEP_LOOKING = 1 }; // what a language's handler answers

// EXCEPTION_RECORD, CONTEXT and DISPATCHER_CONTEXT as programs and their handlers see them.
struct Record64 { uint32_t code, flags; uint64_t next, address; uint32_t count, pad; uint64_t info[15]; };
struct Dispatcher64 { uint64_t pc, image, entry, frame, target, context, handler, data, history; uint32_t scope, fill; };
struct Context64 {
    uint64_t home[6];
    uint32_t flags, mxcsr;
    uint16_t segments[6];
    uint32_t eflags;
    uint64_t debug[6];
    uint64_t r[16]; // as the processor numbers them
    uint64_t rip;
    unsigned char floats[512]; // as fxsave writes them
    unsigned char vectors[464];
    Xmm &x(int n) { return reinterpret_cast<Xmm *>(floats + 160)[n]; }
};
static_assert(sizeof(Record64) == 152 && sizeof(Dispatcher64) == 80 && sizeof(Context64) == 1232);
enum { RSP = 4 };

uint64_t room64(Cpu64 *c, uint64_t size); // zeros on the program's stack
template <class T> T *room(Cpu64 *c) { return reinterpret_cast<T *>(room64(c, sizeof(T))); }
template <class T> T *at_place(uint64_t address) { return reinterpret_cast<T *>(address); }
inline uint64_t number(const void *place) { return reinterpret_cast<uint64_t>(place); }
void write_context64(Context64 *out, const Cpu64 &at);
void read_context64(Cpu64 *c, const Context64 *from);

std::string describe64(const Record64 *r);

// What to do after the handlers were asked. LEFT: one took over, and c says where it goes. CHANGED: carry on with the
// registers now in c, which a handler set. SAME: carry on as if nothing happened.
enum class Next { LEFT, CHANGED, SAME };
Next dispatch64(Cpu64 *c, Record64 *record, const Cpu64 &at);
// Raises an exception from a Windows call that the program made. True: c is where a handler took it. False: carry on.
bool raise64(Cpu64 *c, uint32_t code, uint32_t flags, const uint64_t *info, uint32_t count);
// Leaves every frame below `frame`, calling their handlers, and asks that one to clean up as far as it leaves. *at becomes its state.
// False when one of them went elsewhere. from: the program as it called Windows.
bool unwind64(Cpu64 *c, const Cpu64 &from, uint64_t frame, uint64_t target, Record64 *record, uint64_t original, Context64 *at);
// Throws a C++ object: its place, what the compiler wrote about it, and the start of the module from which that counts.
void throw64(Cpu64 *c, uint64_t object, uint64_t thrown, uint64_t image);
void crt_throw64(Cpu64 *c, const char *name, const char *what); // one of the library's own, "bad_cast" and so on
void forget_frames64(uint64_t stack, uint64_t below); // on the stack that has this address, those below the other one are gone
uint64_t primary_entry64(uint64_t image, uint64_t entry); // of the function that a piece belongs to

#endif
