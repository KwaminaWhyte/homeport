// What the linker takes from Microsoft's static start-up library otherwise: starting and ending the DLL, and delete.
#include "string71.h"
extern "C" {
int _fltused = 0;
__declspec(dllimport) void *__cdecl realloc(void *, size_t);
typedef void(__cdecl *Plain)();
#pragma section(".CRT$XCA", long, read)
#pragma section(".CRT$XCZ", long, read)
__declspec(allocate(".CRT$XCA")) Plain first_of_all = nullptr;
__declspec(allocate(".CRT$XCZ")) Plain last_of_all = nullptr;
static Plain *at_end;
static size_t used, room;
int __cdecl atexit(Plain function)
{
    if (used == room) at_end = static_cast<Plain *>(realloc(at_end, (room = room ? 2 * room : 16) * sizeof(Plain)));
    return at_end[used++] = function, 0;
}
int __stdcall start_dll(void *, unsigned long why, void *)
{
    if (why == 1) for (Plain *p = &first_of_all; p < &last_of_all; ++p) if (*p) (*p)();
    if (why == 0) while (used) at_end[--used]();
    return 1;
}
extern const void *const type_info_table[1] __asm__("??_7type_info@@6B@") = {nullptr}; // the compiler wants it and nothing calls through it
}
#pragma comment(linker, "/merge:.CRT=.rdata")
void __cdecl operator delete(void *block) noexcept { free(block); }
void __cdecl operator delete(void *block, size_t) noexcept { free(block); }
