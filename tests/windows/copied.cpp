// Copies that a program makes of its own functions, and puts together in memory with rep movsb: sound mixers of around 2000 do it.
// A copy with the same bytes runs what was converted; one that was changed runs step by step. Both give what the function itself
// gives. Where the handler of a fault is told that it happened shows which way it was: a converted function only knows its beginning.
#include "report.h"
typedef unsigned char u8;
API u8 *__stdcall VirtualAlloc(void *, u32, u32, u32);
struct Pointers { Record *record; void *context; };
#define NOINLINE __declspec(noinline)
#define END __asm int 3 __asm int 3 __asm int 3 __asm int 3 // where the bytes of a function end

alignas(16) static float volumes[4] = {0.5f, -0.25f, 0.125f, 2};
alignas(16) static float mixed[3][64];
static short sound[256];

// Mixes sound into out as floats, louder with each step, and counts in what is left: MMX, SSE and the x87 in one function.
static __declspec(naked) int __cdecl mix(const short *, float *, int, float)
{
    __asm {
        push ebp
        mov ebp, esp
        push esi
        push edi
        mov esi, [ebp + 8]
        mov edi, [ebp + 12]
        mov ecx, [ebp + 16]
        movss xmm7, dword ptr [ebp + 20]
        shufps xmm7, xmm7, 0
        movaps xmm6, xmmword ptr volumes
        mulps xmm7, xmm6
        xor eax, eax
        sub ecx, 4
        js done
    more:
        movq mm0, qword ptr [esi]
        pxor mm1, mm1
        movq mm2, mm0
        punpcklwd mm0, mm1
        punpckhwd mm2, mm1
        pslld mm0, 16
        pslld mm2, 16
        psrad mm0, 15
        psrad mm2, 15
        cvtpi2ps xmm0, mm0
        cvtpi2ps xmm1, mm2
        movlhps xmm0, xmm1
        mulps xmm0, xmm7
        addps xmm0, xmmword ptr [edi]
        movaps xmmword ptr [edi], xmm0
        addps xmm7, xmm6
        cvtss2si edx, xmm0
        add eax, edx
        add esi, 8
        add edi, 16
        sub ecx, 4
        jns more
    done:
        emms
        fld dword ptr [ebp + 20]
        fmul dword ptr volumes + 12
        fsub dword ptr volumes
        push ecx
        fistp dword ptr [esp]
        pop ecx
        add eax, ecx
        add eax, 1234
        pop edi
        pop esi
        pop ebp
        ret
        END
    }
}
typedef int(__cdecl *Mix)(const short *, float *, int, float);

// Long enough to be looked for, and faults in its middle when the pointer is bad.
static __declspec(naked) u32 __cdecl reads(u32) { __asm {
        mov ecx, [esp + 4]
        mov eax, 1
        add eax, 2
        add eax, 3
        add eax, 4
        add eax, 5
        add eax, 6
        add eax, 7
        add eax, 8
        add eax, dword ptr [ecx]
        add eax, 9
        ret
        END } }
enum { FAULTS_AT = 30 };

static NOINLINE u32 __cdecl one_more(u32 v) { return v + 1; }
// Its call is counted from where it lies, so the copy calls something else: what the test puts there.
static __declspec(naked) u32 __cdecl calls(u32) { __asm {
        push dword ptr [esp + 4]
        call one_more
        add esp, 4
        add eax, 1
        add eax, 1
        add eax, 1
        add eax, 1
        add eax, 1
        add eax, 1
        add eax, 1
        add eax, 1
        ret
        END } }

typedef u32(__cdecl *Function)(u32);
static Record seen;
static int keep(Pointers *p) { seen = *p->record; return 1; }
NOINLINE static u32 guarded(void *code, u32 v)
{
    __try {
        return ((Function)code)(v);
    } __except (keep((Pointers *)_exception_info())) {
        return seen.code;
    }
}

static u8 *memory;
static NOINLINE void move(void *to, const void *from, u32 count)
{
    __asm {
        mov esi, from
        mov edi, to
        mov ecx, count
        rep movsb
    }
}
template <typename F> static u8 *copy(F *from)
{
    u8 *at = memory;
    u32 size = 0;
    while (*(u32 *)((u32)from + size) != 0xcccccccc) ++size;
    move(at, (const void *)from, size);
    memory += size + 15 & ~15u;
    return at;
}
static bool same_sound(int a, int b)
{
    for (int i = 0; i < 64; ++i) if (((u32 *)mixed[a])[i] != ((u32 *)mixed[b])[i]) return false;
    return true;
}

extern "C" void start()
{
    memory = VirtualAlloc(nullptr, 0x10000, 0x3000, 0x40);
    for (int i = 0; i < 256; ++i) sound[i] = (short)(i * 7919);

    u8 *at = copy(mix);
    const int one = mix(sound, mixed[0], 64, 0.75f), two = ((Mix)at)(sound, mixed[1], 64, 0.75f);
    say("a copied mixer", one == two && same_sound(0, 1) && mixed[0][5] != 0);
    u8 *number = at;
    while (*(u32 *)number != 1234) ++number;
    *(u32 *)number = 1235;
    const int three = ((Mix)at)(sound, mixed[2], 64, 0.75f);
    say("with one number changed, step by step", three == one + 1 && same_sound(0, 2));
    *(u32 *)number = 1234;
    say("and changed back", ((Mix)at)(sound, mixed[1], 64, 0.75f) != 0 && mix(sound, mixed[0], 64, 0.75f) != 0 && same_sound(0, 1));

    u8 *reader = copy(reads);
    u32 five = 5;
    say("a copy of a function that reads", ((Function)reader)((u32)&five) == reads((u32)&five) && reads((u32)&five) == 50);
    say("it runs what was converted", guarded(reader, 0x10) == 0xc0000005u && seen.address == reader);
    say("the function itself is not taken for its copy", guarded((void *)reads, 0x10) == 0xc0000005u && seen.address == (void *)reads);
    reader[6] = 2; // mov eax, 1 becomes 513
    say("changed, it runs step by step", ((Function)reader)((u32)&five) == 50 + 512 && guarded(reader, 0x10) == 0xc0000005u && seen.address == reader + FAULTS_AT);
    reader[6] = 0;
    say("changed back, as before", guarded(reader, 0x10) == 0xc0000005u && seen.address == reader);

    u8 *first = memory; // push [esp + 4]; call the copy; add esp, 4; ret, and one that jumps there from far
    memory += 1024;
    const u8 caller[] = {0xff, 0x74, 0x24, 4, 0xe8, 0, 0, 0, 0, 0x83, 0xc4, 4, 0xc3}, jump[] = {0xe9, 0, 0, 0, 0};
    memcpy(first, caller, sizeof caller), *(u32 *)(first + 5) = (u32)reader - (u32)(first + 9);
    memcpy(first + 600, jump, sizeof jump), *(u32 *)(first + 601) = (u32)reader - (u32)(first + 605);
    say("called from written code", ((Function)first)((u32)&five) == 50 && guarded(first, 0x10) == 0xc0000005u && seen.address == reader);
    say("jumped to from written code", ((Function)(first + 600))((u32)&five) == 50 && guarded(first + 600, 0x10) == 0xc0000005u && seen.address == reader);

    memory += 0x4000; // room on both sides for where the call goes
    u8 *caller_copy = copy(calls);
    const u8 hundred[] = {0xb8, 100, 0, 0, 0, 0xc3}; // mov eax, 100; ret
    memcpy(caller_copy + ((u32)one_more - (u32)calls), hundred, sizeof hundred);
    say("a call that is counted from the copy", ((Function)caller_copy)(1) == 108 && calls(1) == 10);
    ExitProcess(failures);
}
