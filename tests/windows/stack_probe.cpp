// Room on the stack as the old GCC for Windows makes it: _alloca leaves the stack lower than it found it, so it cannot end in a
// return and jumps to its return address.
#include "report.h"

extern "C" u32 __cdecl sum_on_stack(u32 count, u32 rounds); // rounds * (0 + 1 + ... + count - 1), each round with new room
__asm__(R"(
    .intel_syntax noprefix
    .text
alloca_probe: # eax: how much
    push ecx
    mov ecx, esp
    add ecx, 8
next_page:
    cmp eax, 0x1000
    jb last_page
    sub ecx, 0x1000
    or dword ptr [ecx], 0
    sub eax, 0x1000
    jmp next_page
last_page:
    sub ecx, eax
    or dword ptr [ecx], 0
    mov eax, esp
    mov esp, ecx
    mov ecx, [eax]
    mov eax, [eax + 4]
    jmp eax

    .globl _sum_on_stack
_sum_on_stack:
    push ebp
    mov ebp, esp
    push ebx
    push esi
    push edi
    xor ebx, ebx
    mov edi, [ebp + 12]
next_round:
    mov eax, [ebp + 8]
    shl eax, 2
    mov ecx, 0x1234
    call alloca_probe
    cmp ecx, 0x1234 # which it keeps
    jne done
    xor esi, esi
fill:
    mov [esp + esi * 4], esi
    inc esi
    cmp esi, [ebp + 8]
    jb fill
add_up:
    dec esi
    add ebx, [esp + esi * 4]
    test esi, esi
    jne add_up
    dec edi
    jne next_round
done:
    mov eax, ebx
    lea esp, [ebp - 12]
    pop edi
    pop esi
    pop ebx
    pop ebp
    ret
    .att_syntax
)");

extern "C" void start()
{
    say("a little room", sum_on_stack(10, 1) == 45);
    say("more than a page", sum_on_stack(5000, 1) == 12497500);
    say("again and again", sum_on_stack(1500, 40) == 40 * 1124250);
    ExitProcess(failures);
}
