// What the linker takes from Microsoft's static start-up library otherwise: starting and ending, new and delete, and 64-bit division of
// 32-bit code. For the DLL, and with KIT_PROGRAM for a program that is tried with it (tests/cpp).
#include "vcruntime_new.h"
#include "vcruntime_typeinfo.h"
#include "corecrt_malloc.h"
extern "C" {
int _fltused = 0;
typedef void(__cdecl *Plain)();
#pragma section(".CRT$XCA", long, read)
#pragma section(".CRT$XCZ", long, read)
__declspec(allocate(".CRT$XCA")) Plain first_of_all = nullptr;
__declspec(allocate(".CRT$XCZ")) Plain last_of_all = nullptr;
int __stdcall DllMain(void *, unsigned long, void *);
static Plain *at_end;
static size_t used, room;
int __cdecl atexit(Plain function)
{
    if (used == room) at_end = static_cast<Plain *>(realloc(at_end, (room = room ? 2 * room : 64) * sizeof(Plain)));
    return at_end[used++] = function, 0;
}
#ifdef KIT_PROGRAM
}
int main();
extern "C" __declspec(dllimport) __declspec(noreturn) void __cdecl exit(int);
extern "C" void start()
{
    for (Plain *p = &first_of_all; p < &last_of_all; ++p) if (*p) (*p)();
    const int result = main();
    while (used) at_end[--used]();
    exit(result);
}
extern "C" {
#else
int __stdcall start_dll(void *module, unsigned long why, void *reserved)
{
    if (why == 1) for (Plain *p = &first_of_all; p < &last_of_all; ++p) if (*p) (*p)();
    if (why == 0) while (used) at_end[--used]();
    return DllMain(module, why, reserved);
}
#endif
}
#pragma comment(linker, "/merge:.CRT=.rdata")
__type_info_node __type_info_root_node;
extern "C" const void *const type_info_table[1] __asm__("??_7type_info@@6B@") = {nullptr}; // the compiler wants it and nothing calls through it
type_info::~type_info() noexcept {}
namespace std { const nothrow_t nothrow = nothrow_t{}; [[noreturn]] _CRTIMP2 void __cdecl _Xbad_alloc(); }
void *__cdecl operator new(size_t size)
{
    for (;;) {
        if (void *block = malloc(size ? size : 1)) return block;
        if (!_callnewh(size)) std::_Xbad_alloc();
    }
}
void *__cdecl operator new[](size_t size) { return operator new(size); }
void *__cdecl operator new(size_t size, const std::nothrow_t &) noexcept { return malloc(size ? size : 1); }
void *__cdecl operator new[](size_t size, const std::nothrow_t &) noexcept { return malloc(size ? size : 1); }
void __cdecl operator delete(void *block) noexcept { free(block); }
void __cdecl operator delete[](void *block) noexcept { free(block); }
void __cdecl operator delete(void *block, size_t) noexcept { free(block); }
void __cdecl operator delete[](void *block, size_t) noexcept { free(block); }
#ifndef _WIN64
// Dividend and divisor on the stack, 8 bytes each, which the callee clears; the answer in edx:eax.
struct Both { unsigned long long quotient, rest; };
static Both __cdecl divided(unsigned long long a, unsigned long long b)
{
    unsigned long long quotient = 0, rest = 0;
    for (int i = 63; i >= 0; --i) {
        const bool carry = rest >> 63;
        rest = rest << 1 | (a >> i & 1);
        if (carry || rest >= b) rest -= b, quotient |= 1ull << i;
    }
    return {quotient, rest};
}
extern "C" {
unsigned long long __cdecl divided_whole(unsigned long long a, unsigned long long b) { return divided(a, b).quotient; }
unsigned long long __cdecl divided_rest(unsigned long long a, unsigned long long b) { return divided(a, b).rest; }
long long __cdecl divided_signed(long long a, long long b) { const unsigned long long q = divided(a < 0 ? 0ull - a : a, b < 0 ? 0ull - b : b).quotient; return (a < 0) != (b < 0) ? 0ull - q : q; }
long long __cdecl divided_signed_rest(long long a, long long b) { const unsigned long long r = divided(a < 0 ? 0ull - a : a, b < 0 ? 0ull - b : b).rest; return a < 0 ? 0ull - r : r; }
#define KIT_DIVIDE(name, function) __declspec(naked) void __cdecl name() { __asm { \
    __asm push dword ptr [esp + 16] __asm push dword ptr [esp + 16] __asm push dword ptr [esp + 16] __asm push dword ptr [esp + 16] \
    __asm call function __asm add esp, 16 __asm ret 16 } }
KIT_DIVIDE(_aulldiv, divided_whole)
KIT_DIVIDE(_aullrem, divided_rest)
KIT_DIVIDE(_alldiv, divided_signed)
KIT_DIVIDE(_allrem, divided_signed_rest)
}
#endif
#ifndef KIT_PROGRAM
#include "ehdata.h"
extern "C" __declspec(dllexport) void *__cdecl __AdjustPointer(void *object, const PMD &place)
{
    char *at = static_cast<char *>(object) + place.mdisp;
    if (place.pdisp >= 0) at += place.pdisp + *reinterpret_cast<int *>(*reinterpret_cast<char **>(static_cast<char *>(object) + place.pdisp) + place.vdisp);
    return at;
}
#endif
