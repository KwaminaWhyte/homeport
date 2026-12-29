// What a compiler's library does, for the test programs only.
#include "tiny_windows.h"

extern "C" {
int _fltused;
extern const void *type_info_table[1] __asm__("??_7type_info@@6B@") = {nullptr};
int _purecall() { ExitProcess(99); }
#pragma function(memset, memcpy)
void *memset(void *to, int value, u64 n) { for (u64 i = 0; i < n; ++i) ((volatile char *)to)[i] = (char)value; return to; }
void *memcpy(void *to, const void *from, u64 n) { for (u64 i = 0; i < n; ++i) ((volatile char *)to)[i] = ((const char *)from)[i]; return to; }

}
void operator delete(void *, decltype(sizeof 0)) {} // nothing here is made with new
extern "C" {
// Variables with a copy per thread.
#pragma section(".tls", read, write)
#pragma section(".tls$ZZZ", read, write)
__declspec(allocate(".tls")) char tls_first = 0;
__declspec(allocate(".tls$ZZZ")) char tls_last = 0;
u32 _tls_index;
struct TlsDirectory { char *first, *last; u32 *index; void **callbacks; u32 zeros, flags; };
static void *no_callbacks[1];
extern const TlsDirectory _tls_used = {&tls_first, &tls_last, &_tls_index, no_callbacks, 0, 0};
}
#pragma comment(linker, "/include:_tls_used")

// Touches every page of a large frame, as Microsoft's does. rax: how much, which it keeps.
__asm__(".att_syntax\n.text\n.globl __chkstk\n__chkstk:\n"
        "pushq %rcx\npushq %rax\ncmpq $0x1000, %rax\nleaq 24(%rsp), %rcx\njb chkstk_2\n"
        "chkstk_1: subq $0x1000, %rcx\norl $0, (%rcx)\nsubq $0x1000, %rax\ncmpq $0x1000, %rax\nja chkstk_1\n"
        "chkstk_2: subq %rax, %rcx\norl $0, (%rcx)\npopq %rax\npopq %rcx\nretq\n.intel_syntax noprefix\n");
