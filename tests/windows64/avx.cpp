// What a program may keep in the 32-byte registers, and what the processor says of itself.
#include "report.h"

struct Record { u32 code, flags; Record *next; void *address; u32 count; u64 info[15]; };
struct Pointers { Record *record; u8 *context; };
API HANDLE CreateThread(void *, u64, u32 (*)(void *), void *, u32, u32 *);
API u32 WaitForSingleObject(HANDLE, u32);
API int CloseHandle(HANDLE);
API void *AddVectoredExceptionHandler(u32, long (*)(Pointers *));
API u32 RemoveVectoredExceptionHandler(void *);
API void *ConvertThreadToFiber(void *);
API void *CreateFiber(u64, void (*)(void *), void *);
API void SwitchToFiber(void *);
API void DeleteFiber(void *);
API int IsProcessorFeaturePresent(u32);
API u64 GetEnabledXStateFeatures();

extern "C" {
void processor(u32 leaf, u32 part, u32 *four);
u64 enabled_state();
void hold_wide(const u8 *in, u8 *out, u64 rounds);  // keeps two registers through a loop without calls
void fault_wide(const u8 *in, u8 *out);             // reads from address 0 while it holds one
void wipe_wide();
void save_wide(const u8 *in, u8 *area, u8 *out);
void switch_wide(const u8 *in, u8 *out, void (*go)(void *), void *fiber); // xmm6 is kept through a call, as Windows says
int random_number(u64 *out);
}
__asm__(R"(.att_syntax
.text
.globl processor
processor:
pushq %rbx
movl %ecx, %eax
movl %edx, %ecx
cpuid
movl %eax, (%r8)
movl %ebx, 4(%r8)
movl %ecx, 8(%r8)
movl %edx, 12(%r8)
popq %rbx
retq
.globl enabled_state
enabled_state:
xorl %ecx, %ecx
xgetbv
shlq $32, %rdx
orq %rdx, %rax
retq
.globl hold_wide
hold_wide:
vmovdqu (%rcx), %ymm1
vmovdqu 32(%rcx), %ymm5
hold_loop:
vpermq $0x4e, %ymm1, %ymm1
vpermq $0x4e, %ymm5, %ymm5
decq %r8
jnz hold_loop
vmovdqu %ymm1, (%rdx)
vmovdqu %ymm5, 32(%rdx)
vzeroupper
retq
.globl fault_wide
fault_wide:
vmovdqu (%rcx), %ymm1
xorl %eax, %eax
movq (%rax), %r10
vmovdqu %ymm1, (%rdx)
vzeroupper
retq
.globl wipe_wide
wipe_wide:
vpcmpeqd %ymm0, %ymm0, %ymm0
vmovdqa %ymm0, %ymm1
vmovdqa %ymm0, %ymm5
retq
.globl save_wide
save_wide:
vmovdqu (%rcx), %ymm1
movq %rdx, %r9
xorl %edx, %edx
movl $7, %eax
xsave (%r9)
vzeroall
movl $7, %eax
xrstor (%r9)
vmovdqu %ymm1, (%r8)
vzeroupper
retq
.globl switch_wide
switch_wide:
pushq %rbx
subq $48, %rsp
movdqu %xmm6, 32(%rsp)
movq %rdx, %rbx
vmovdqu (%rcx), %ymm6
movq %r9, %rcx
callq *%r8
movdqu %xmm6, (%rbx)
movdqu 32(%rsp), %xmm6
vzeroupper
addq $48, %rsp
popq %rbx
retq
.globl random_number
random_number:
xorl %eax, %eax
rdrand %rdx
movq %rdx, (%rcx)
setc %al
retq
.p2align 4
.intel_syntax noprefix
)");

static bool same(const u8 *a, const u8 *b, u32 count)
{
    for (u32 i = 0; i < count; ++i) if (a[i] != b[i]) return false;
    return true;
}
struct Job { u8 in[64], out[64]; };
static u32 holds(void *p) { return hold_wide(((Job *)p)->in, ((Job *)p)->out, 400000), 0; }

static void *main_fiber, *other_fiber;
static u8 there[64];
static void on_fiber(void *in)
{
    switch_wide((const u8 *)in, there, SwitchToFiber, main_fiber);
    wipe_wide();
    SwitchToFiber(main_fiber);
}

static u64 readable = 5;
static long repairs(Pointers *p)
{
    wipe_wide();
    *(u64 **)(p->context + 0x78) = &readable; // rax
    return -1; // EXCEPTION_CONTINUE_EXECUTION
}

typedef u32 Four __attribute__((vector_size(16)));
typedef int Four_ __attribute__((vector_size(16)));
static u32 turned(u32 v, int n) { return v >> n | v << (32 - n); }
static const u32 constants[64] = {
    0x428a2f98, 0x71374491, 0xb5c0fbcf, 0xe9b5dba5, 0x3956c25b, 0x59f111f1, 0x923f82a4, 0xab1c5ed5,
    0xd807aa98, 0x12835b01, 0x243185be, 0x550c7dc3, 0x72be5d74, 0x80deb1fe, 0x9bdc06a7, 0xc19bf174,
    0xe49b69c1, 0xefbe4786, 0x0fc19dc6, 0x240ca1cc, 0x2de92c6f, 0x4a7484aa, 0x5cb0a9dc, 0x76f988da,
    0x983e5152, 0xa831c66d, 0xb00327c8, 0xbf597fc7, 0xc6e00bf3, 0xd5a79147, 0x06ca6351, 0x14292967,
    0x27b70a85, 0x2e1b2138, 0x4d2c6dfc, 0x53380d13, 0x650a7354, 0x766a0abb, 0x81c2c92e, 0x92722c85,
    0xa2bfe8a1, 0xa81a664b, 0xc24b8b70, 0xc76c51a3, 0xd192e819, 0xd6990624, 0xf40e3585, 0x106aa070,
    0x19a4c116, 0x1e376c08, 0x2748774c, 0x34b0bcb5, 0x391c0cb3, 0x4ed8aa4a, 0x5b9cca4f, 0x682e6ff3,
    0x748f82ee, 0x78a5636f, 0x84c87814, 0x8cc70208, 0x90befffa, 0xa4506ceb, 0xbef9a3f7, 0xc67178f2};

// The digest of "abc", with the processor's instructions for the rounds and the message.
__attribute__((target("sha,sse4.1"))) static void sha256(u32 out[8])
{
    static const u32 start[8] = {0x6a09e667, 0xbb67ae85, 0x3c6ef372, 0xa54ff53a, 0x510e527f, 0x9b05688c, 0x1f83d9ab, 0x5be0cd19};
    u32 w[64] = {0x61626380}, plain[64];
    w[15] = 24;
    bool right = true;
    for (int i = 0; i < 16; ++i) plain[i] = w[i];
    for (int i = 16; i < 64; ++i) plain[i] = plain[i - 16] + (turned(plain[i - 15], 7) ^ turned(plain[i - 15], 18) ^ plain[i - 15] >> 3) + plain[i - 7] + (turned(plain[i - 2], 17) ^ turned(plain[i - 2], 19) ^ plain[i - 2] >> 10);
    for (int i = 16; i < 64; i += 4) {
        Four a = {w[i - 16], w[i - 15], w[i - 14], w[i - 13]}, b = {w[i - 12], w[i - 11], w[i - 10], w[i - 9]}, d = {w[i - 4], w[i - 3], w[i - 2], w[i - 1]};
        Four sum = (Four)__builtin_ia32_sha256msg1((Four_)a, (Four_)b) + Four{w[i - 7], w[i - 6], w[i - 5], w[i - 4]};
        Four next = (Four)__builtin_ia32_sha256msg2((Four_)sum, (Four_)d);
        for (int k = 0; k < 4; ++k) w[i + k] = next[k], right &= next[k] == plain[i + k];
    }
    say("the message of SHA-256", right);
    Four abef = {start[5], start[4], start[1], start[0]}, cdgh = {start[7], start[6], start[3], start[2]};
    for (int i = 0; i < 64; i += 4) {
        Four now = {w[i] + constants[i], w[i + 1] + constants[i + 1], 0, 0}, then = {w[i + 2] + constants[i + 2], w[i + 3] + constants[i + 3], 0, 0};
        cdgh = (Four)__builtin_ia32_sha256rnds2((Four_)cdgh, (Four_)abef, (Four_)now);
        abef = (Four)__builtin_ia32_sha256rnds2((Four_)abef, (Four_)cdgh, (Four_)then);
    }
    const u32 end[8] = {abef[3], abef[2], cdgh[3], cdgh[2], abef[1], abef[0], cdgh[1], cdgh[0]};
    for (int i = 0; i < 8; ++i) out[i] = start[i] + end[i];
}

extern "C" void start()
{
    u32 one[4], seven[4], thirteen[4];
    processor(1, 0, one), processor(7, 0, seven), processor(13, 0, thirteen);
    const bool avx = (one[2] >> 26 & 7) == 7 && (seven[1] >> 5 & 1); // XSAVE, OSXSAVE and AVX; AVX2
    say("the processor has AVX and AVX2", avx);
    say("the system keeps the wide registers", enabled_state() == 7 && GetEnabledXStateFeatures() == 7 && thirteen[0] == 7 && thirteen[1] == 832);
    bool told = true;
    static const u32 features[] = {3, 6, 10, 12, 17, 28, 32, 36, 39, 40};
    for (u32 what : features) told &= IsProcessorFeaturePresent(what) != 0;
    say("the system tells the same", told && !IsProcessorFeaturePresent(41) && !IsProcessorFeaturePresent(7)); // no AVX512, no 3DNow!
    if (!avx) ExitProcess(99);

    static Job jobs[4];
    HANDLE threads[4];
    for (int i = 0; i < 4; ++i) {
        for (int k = 0; k < 64; ++k) jobs[i].in[k] = (u8)(i * 67 + k * 3 + 1);
        threads[i] = CreateThread(nullptr, 0, holds, &jobs[i], 0, nullptr);
    }
    bool right = true;
    for (int i = 0; i < 4; ++i) WaitForSingleObject(threads[i], ~0u), CloseHandle(threads[i]), right &= same(jobs[i].in, jobs[i].out, 64);
    say("threads that take turns keep their own", right);

    static u8 out[64];
    main_fiber = ConvertThreadToFiber(nullptr), other_fiber = CreateFiber(0, on_fiber, jobs[3].in);
    switch_wide(jobs[0].in, out, SwitchToFiber, other_fiber);
    const bool first = same(out, jobs[0].in, 16);
    switch_wide(jobs[2].in, out, SwitchToFiber, other_fiber);
    say("fibers keep their own", first && same(out, jobs[2].in, 16) && same(there, jobs[3].in, 16));
    DeleteFiber(other_fiber);
    void *handler = AddVectoredExceptionHandler(1, repairs);
    fault_wide(jobs[1].in, out);
    RemoveVectoredExceptionHandler(handler);
    say("an exception that is mended keeps them", same(out, jobs[1].in, 32));

    alignas(64) static u8 area[832];
    save_wide(jobs[2].in, area, out);
    say("xsave and xrstor", same(out, jobs[2].in, 32) && (area[512] & 7) == 7 && same(area + 160 + 16, jobs[2].in, 16) && same(area + 576 + 16, jobs[2].in + 16, 16));

    u32 digest[8];
    static const u32 known[8] = {0xba7816bf, 0x8f01cfea, 0x414140de, 0x5dae2223, 0xb00361a3, 0x96177a9c, 0xb410ff61, 0xf20015ad};
    if (seven[1] >> 29 & 1) sha256(digest), say("SHA-256 of abc", same((const u8 *)digest, (const u8 *)known, 32));
    else say("SHA instructions", false);
    u64 a = 0, b = 0;
    say("random numbers", random_number(&a) && random_number(&b) && a != b && a && b);
    ExitProcess(failures);
}
