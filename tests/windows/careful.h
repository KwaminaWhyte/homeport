// Calls that are watched: whether the program's stack comes back as it was, and whether a structure's neighbours are left alone.
#pragma once
#include "tiny_windows.h"

// Calls a __stdcall function with count words. left gets how far the stack is from where it was: 0 when all of them are gone.
extern "C" __declspec(naked, noinline) inline u32 __cdecl call_and_measure(void *, const u32 *, u32, int *)
{
    __asm {
        push ebp
        mov ebp, esp
        push esi
        push edi
        push ebx
        mov ecx, [ebp + 16]
        mov esi, [ebp + 12]
        mov ebx, esp
        mov edi, 0x1234abcd
    next:
        test ecx, ecx
        jz ready
        push dword ptr [esi + ecx * 4 - 4]
        dec ecx
        jmp next
    ready:
        call dword ptr [ebp + 8]
        sub ebx, esp
        xor edi, 0x1234abcd
        or ebx, edi
        mov ecx, [ebp + 20]
        mov [ecx], ebx
        lea esp, [ebp - 12]
        pop ebx
        pop edi
        pop esi
        pop ebp
        ret
    }
}

static bool stack_kept = true; // so far
template <class T> static u32 word_of(T value)
{
    static_assert(sizeof value == 4, "one word on the stack");
    u32 word;
    memcpy(&word, &value, 4);
    return word;
}
static u32 word_of(decltype(nullptr)) { return 0; }
template <int Slot, class... A> static u32 careful(void *object, A... arguments)
{
    const u32 words[] = {word_of(object), word_of(arguments)...};
    int left = 1;
    u32 result = call_and_measure((*(void ***)object)[Slot], words, sizeof words / 4, &left);
    if (left) stack_kept = false;
    return result;
}

// Memory with marks around it.
template <class T> struct Fenced {
    u32 before[4] = {0xfe0cedaa, 0xfe0cedab, 0xfe0cedac, 0xfe0cedad};
    T value;
    u32 after[4] = {0xfe0cedba, 0xfe0cedbb, 0xfe0cedbc, 0xfe0cedbd};
    bool kept() const
    {
        for (u32 i = 0; i < 4; ++i) {
            if (before[i] != 0xfe0cedaa + i || after[i] != 0xfe0cedba + i) return false;
        }
        return true;
    }
};
static bool same_bytes(const void *a, const void *b, u32 size)
{
    for (u32 i = 0; i < size; ++i) {
        if (((const unsigned char *)a)[i] != ((const unsigned char *)b)[i]) return false;
    }
    return true;
}
template <int N> struct Fields { float field[N]; };
