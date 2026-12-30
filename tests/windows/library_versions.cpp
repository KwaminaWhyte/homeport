// The C libraries of Visual C++ 2003 to 2013, for 32-bit programs.
#include "report.h"
#define NOINLINE __attribute__((noinline))
#include "library_versions.h"

extern "C" int _fltused = 0;
void operator delete(void *block, u32) noexcept { free(block); }
#pragma function(memset, memcpy)
extern "C" void *memset(void *to, int value, u32 n) { for (u32 i = 0; i < n; ++i) ((volatile char *)to)[i] = (char)value; return to; }
extern "C" void *memcpy(void *to, const void *from, u32 n) { for (u32 i = 0; i < n; ++i) ((volatile char *)to)[i] = ((const char *)from)[i]; return to; }
extern "C" const void *type_info_table[1] __asm__("??_7type_info@@6B@") = {nullptr};

extern "C" void start()
{
    versions();
    ExitProcess(failures);
}
