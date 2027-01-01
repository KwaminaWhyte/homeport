// A 64-bit Windows program with a function that no list and no pointer tells of, for test_unfound.py. tests/windows/unfound.cpp is the
// same for 32-bit programs.
#include "report.h"
API u8 *VirtualAlloc(void *, u64, u32, u32);

extern "C" int known(int);
asm(".globl known\nknown: lea eax, [rcx + 1]\n ret\n .fill 44, 1, 0xcc\n"
    "imul eax, ecx, 7\n xor eax, 0x1234\n add eax, 3\n ret\n .fill 16, 1, 0xcc\n");

static volatile u32 mixed = 0x5a5a5a5a ^ 4; // `known` is 4 bytes long, and 0xcc fills what lies between the two

extern "C" void start()
{
    bool right = known(4) == 5;
    u8 *at = (u8 *)((u64)&known + (mixed ^ 0x5a5a5a5a));
    while (*at == 0xcc) ++at;
    for (int i = 0; i < 3; ++i) right = right && ((int (*)(int))(void *)at)(i) == ((i * 7) ^ 0x1234) + 3;
    static const u8 code[] = {0xb8, 42, 0, 0, 0, 0xc3}; // mov eax, 42; ret
    u8 *own = VirtualAlloc(nullptr, 0x1000, 0x3000, 0x40);
    memcpy(own, code, sizeof code);
    right = right && ((int (*)())(void *)own)() == 42;
    ExitProcess(right ? 0 : 1);
}
