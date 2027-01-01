// A 32-bit Windows program with a function that no list and no pointer tells of, for test_unfound.py: its place is worked out while it runs.
// The converted program runs it step by step and writes its place down. It also writes a function of its own, which is no place to convert.
#include "report.h"
API unsigned char *__stdcall VirtualAlloc(void *, u32, u32, u32);

extern "C" int known(int);
asm(".globl _known\n_known: mov eax, [esp + 4]\n inc eax\n ret\n .fill 45, 1, 0xcc\n"
    "imul eax, [esp + 4], 7\n xor eax, 0x1234\n add eax, 3\n ret\n .fill 16, 1, 0xcc\n");

static volatile u32 mixed = 0x5a5a5a5a ^ 6; // `known` is 6 bytes long, and 0xcc fills what lies between the two

extern "C" void __stdcall start()
{
    const u32 place = u32(&known) + (mixed ^ 0x5a5a5a5a);
    bool right = known(4) == 5;
    unsigned char *at = (unsigned char *)place;
    while (*at == 0xcc) ++at;
    for (int i = 0; i < 3; ++i) right = right && ((int (*)(int))at)(i) == ((i * 7) ^ 0x1234) + 3;
    static const unsigned char code[] = {0xb8, 42, 0, 0, 0, 0xc3}; // mov eax, 42; ret
    unsigned char *own = VirtualAlloc(nullptr, 0x1000, 0x3000, 0x40);
    memcpy(own, code, sizeof code);
    right = right && ((int (*)())(void *)own)() == 42;
    ExitProcess(right ? 0 : 1);
}
