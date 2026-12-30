// Writes a function with an instruction that does not run step by step. It must end with a message that names it.
#include "tiny_windows.h"
API unsigned char *__stdcall VirtualAlloc(void *, u32, u32, u32);

extern "C" void start()
{
    static const unsigned char code[] = {0x90, 0x40, 0x66, 0x0f, 0x3a, 0x63, 0xc1, 0x00, 0xc3}; // nop; inc eax; pcmpistri xmm0, xmm1, 0; ret
    unsigned char *at = VirtualAlloc(nullptr, 0x1000, 0x3000, 0x40);
    memcpy(at, code, sizeof code);
    ((void (*)())(void *)at)();
    ExitProcess(0);
}
