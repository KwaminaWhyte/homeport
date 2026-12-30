// What the compiler calls before it takes more than a page of the stack: eax or rax is how much. Each page is touched in its order, as
// Windows gives the stack page by page.
#ifdef _WIN64
__asm__(".att_syntax\n.text\n.globl __chkstk\n__chkstk:\n"
        "pushq %rcx\npushq %rax\ncmpq $0x1000, %rax\nleaq 24(%rsp), %rcx\njb chkstk_2\n"
        "chkstk_1: subq $0x1000, %rcx\norl $0, (%rcx)\nsubq $0x1000, %rax\ncmpq $0x1000, %rax\nja chkstk_1\n"
        "chkstk_2: subq %rax, %rcx\norl $0, (%rcx)\npopq %rax\npopq %rcx\nretq\n");
#else
extern "C" __declspec(naked) void __cdecl _chkstk() // and takes it: esp is lower after it
{
    __asm {
        push ecx
        lea ecx, [esp + 4]
    page:
        cmp eax, 1000h
        jb last
        sub ecx, 1000h
        test dword ptr [ecx], ecx
        sub eax, 1000h
        jmp page
    last:
        sub ecx, eax
        test dword ptr [ecx], ecx
        mov eax, esp
        mov esp, ecx
        mov ecx, dword ptr [eax]
        mov eax, dword ptr [eax + 4]
        mov dword ptr [esp], eax
        ret
    }
}
#endif
