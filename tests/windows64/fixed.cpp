// A program that cannot move: tests/python/test_starts_over.py puts something where it must be. The linker gives it that place.
#include "report.h"
extern "C" {
extern const char __ImageBase;
API void *VirtualAlloc(void *, u64, u32, u32);
API int VirtualFree(void *, u64, u32);
API u64 VirtualQuery(const void *, void *, u64);
}
enum { RESERVE = 0x2000, COMMIT = 0x1000, RELEASE = 0x8000, FREE = 0x10000, READ_WRITE = 4, SIZE = 0x30000 };
struct Piece { void *base, *whole; u32 first, part; u64 size; u32 state, protect, kind, more; };

static bool is_free(char *at)
{
    Piece piece = {};
    return VirtualQuery(at, &piece, sizeof piece) == sizeof piece && piece.state == FREE && piece.base == at && piece.size >= SIZE;
}
extern "C" void start()
{
    say("it runs where it must", GetModuleHandleA(nullptr) == (HANDLE)&__ImageBase);
    // What changes other programs' code looks for free memory near them, and takes what it finds.
    char *near_it = (char *)&__ImageBase - 0x4000000;
    say("the place before it is free", is_free(near_it));
    for (int i = 0; i < 2; ++i) {
        char *got = (char *)VirtualAlloc(near_it, SIZE, RESERVE | COMMIT, READ_WRITE);
        say("memory at that place", got == near_it && !got[SIZE - 1] && (got[SIZE - 1] = 5) && !is_free(near_it));
        say("nobody else gets it", !VirtualAlloc(near_it + 0x10000, 0x10000, RESERVE, READ_WRITE));
        say("it is given back", VirtualFree(near_it, 0, RELEASE) && is_free(near_it));
    }
    ExitProcess(failures);
}
