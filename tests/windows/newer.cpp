// Instructions newer than SSE4.1 in a 32-bit program that does not ask whether they are there. fuzz.py compares each of them with a
// processor. Here: what stays in the wide registers when threads and fibers take turns, whole computations with a known answer,
// fxsave, and what CPUID says.
#include "report.h"

typedef unsigned char u8;
extern "C" {
__declspec(dllimport) void *__stdcall ConvertThreadToFiber(void *);
__declspec(dllimport) void *__stdcall CreateFiber(u32, void(__stdcall *)(void *), void *);
__declspec(dllimport) void __stdcall SwitchToFiber(void *);
}

static bool same(const u8 *a, const u8 *b, u32 count)
{
    for (u32 i = 0; i < count; ++i) if (a[i] != b[i]) return false;
    return true;
}

struct Job { u8 in[64], out[64]; };
// Swaps the halves of two wide registers an even number of times, so both end as they began.
static u32 __stdcall holds(void *p)
{
    Job *job = (Job *)p;
    u32 rounds = 400000;
    asm volatile("vmovdqu (%1), %%ymm1\n vmovdqu 32(%1), %%ymm5\n"
                 "1: vpermq $0x4e, %%ymm1, %%ymm1\n vpermq $0x4e, %%ymm5, %%ymm5\n decl %0\n jnz 1b\n"
                 "vmovdqu %%ymm1, (%2)\n vmovdqu %%ymm5, 32(%2)\n vzeroupper" : "+r"(rounds) : "r"(job->in), "r"(job->out) : "xmm1", "xmm5", "memory", "cc");
    return 0;
}

static void *main_fiber;
static u8 there[32];
static void __stdcall on_fiber(void *in)
{
    asm volatile("vmovdqu (%0), %%ymm3" : : "r"(in) : "xmm3");
    SwitchToFiber(main_fiber);
    asm volatile("vmovdqu %%ymm3, (%0)" : : "r"(there) : "memory");
    SwitchToFiber(main_fiber);
}

static u32 text_length(const char *text) // as a C library does with SSE4.2: 16 letters at a time until one is 0
{
    u32 at = 0, found;
    do {
        asm volatile("pxor %%xmm0, %%xmm0\n pcmpistri $8, (%1), %%xmm0" : "=c"(found) : "r"(text + at) : "xmm0", "cc");
        at += found;
    } while (found == 16);
    return at;
}
static u32 checksum(const char *text, u32 length)
{
    u32 sum = ~0u;
    for (u32 i = 0; i < length; ++i) asm volatile("crc32b (%1), %0" : "+r"(sum) : "r"(text + i) : "cc");
    return ~sum;
}

struct Processor { u32 a, b, c, d; };
static Processor processor(u32 question)
{
    Processor p;
    asm volatile("cpuid" : "=a"(p.a), "=b"(p.b), "=c"(p.c), "=d"(p.d) : "a"(question), "c"(0));
    return p;
}

extern "C" void __stdcall start()
{
    static Job jobs[4];
    HANDLE threads[4];
    for (int i = 0; i < 4; ++i) {
        for (int k = 0; k < 64; ++k) jobs[i].in[k] = (u8)(i * 67 + k * 3 + 1);
        threads[i] = CreateThread(nullptr, 0, holds, &jobs[i], 0, nullptr);
    }
    bool right = true;
    for (int i = 0; i < 4; ++i) WaitForSingleObject(threads[i], ~0u), CloseHandle(threads[i]), right &= same(jobs[i].in, jobs[i].out, 64);
    say("threads that take turns keep their own wide registers", right);

    main_fiber = ConvertThreadToFiber(nullptr);
    void *other = CreateFiber(0, on_fiber, jobs[3].in);
    static u8 here[32];
    asm volatile("vmovdqu (%0), %%ymm3" : : "r"(jobs[1].in) : "xmm3");
    SwitchToFiber(other);
    asm volatile("vmovdqu %%ymm3, (%0)" : : "r"(here) : "memory");
    SwitchToFiber(other);
    say("fibers keep their own", same(here, jobs[1].in, 32) && same(there, jobs[3].in, 32));

    static const char text[] = "123456789", longer[] = "a text that is longer than one register, and than two";
    say("a text's length with SSE4.2", text_length(text) == 9 && text_length(longer) == sizeof longer - 1);
    say("the checksum of 123456789", checksum(text, 9) == 0xe3069283); // the published check value of CRC-32C

    // The first example of FIPS 197: one block and its key.
    static const u8 plain[16] = {0x32, 0x43, 0xf6, 0xa8, 0x88, 0x5a, 0x30, 0x8d, 0x31, 0x31, 0x98, 0xa2, 0xe0, 0x37, 0x07, 0x34};
    static const u8 key[16] = {0x2b, 0x7e, 0x15, 0x16, 0x28, 0xae, 0xd2, 0xa6, 0xab, 0xf7, 0x15, 0x88, 0x09, 0xcf, 0x4f, 0x3c};
    static const u8 hidden[16] = {0x39, 0x25, 0x84, 0x1d, 0x02, 0xdc, 0x09, 0xfb, 0xdc, 0x11, 0x85, 0x97, 0x19, 0x6a, 0x0b, 0x32};
    static u8 out[16];
#define NEXT_KEY(round) "aeskeygenassist $" #round ", %%xmm1, %%xmm2\n pshufd $0xff, %%xmm2, %%xmm2\n vpslldq $4, %%xmm1, %%xmm3\n vpxor %%xmm3, %%xmm1, %%xmm1\n" \
        "vpslldq $8, %%xmm1, %%xmm3\n vpxor %%xmm3, %%xmm1, %%xmm1\n vpxor %%xmm2, %%xmm1, %%xmm1\n"
#define ROUND(round) NEXT_KEY(round) "aesenc %%xmm1, %%xmm0\n"
    asm volatile("movdqu (%0), %%xmm0\n movdqu (%1), %%xmm1\n pxor %%xmm1, %%xmm0\n" ROUND(1) ROUND(2) ROUND(4) ROUND(8) ROUND(16) ROUND(32) ROUND(64) ROUND(128) ROUND(27)
                 NEXT_KEY(54) "aesenclast %%xmm1, %%xmm0\n movdqu %%xmm0, (%2)" : : "r"(plain), "r"(key), "r"(out) : "xmm0", "xmm1", "xmm2", "xmm3", "memory");
    say("AES of the standard's example", same(out, hidden, 16));

    // fxsave keeps what fxrstor brings back, though everything was changed in between.
    alignas(16) static u8 area[512];
    static double number = 2.5, after;
    static u8 kept[16];
    asm volatile("fninit\n fldl %0\n movdqu (%3), %%xmm6\n fxsave (%2)\n fninit\n fldz\n pxor %%xmm6, %%xmm6\n fxrstor (%2)\n fstpl %1\n movdqu %%xmm6, (%4)\n fninit"
                 : : "m"(number), "m"(after), "r"(area), "r"(jobs[2].in), "r"(kept) : "xmm6", "memory", "st");
    say("fxsave and fxrstor", after == 2.5 && same(kept, jobs[2].in, 16) && same(area + 160 + 6 * 16, kept, 16));

    // fnstenv writes the control word as it was and then masks all exceptions, as fnsave's fresh start does. fldenv brings it back.
    static u32 environment[7];
    static unsigned short asks = 0x272, masked, again;
    asm volatile("fninit\n fldcw %2\n fnstenv (%3)\n fnstcw %0\n fldenv (%3)\n fnstcw %1\n fninit" : "=m"(masked), "=m"(again) : "m"(asks), "r"(environment) : "memory");
    say("fnstenv masks the exceptions", masked == 0x27f && again == 0x272 && (environment[0] & 0xffff) == 0x272);

    u32 one = 0, two = 0, good_one, good_two;
    asm volatile("rdrand %0\n sbbl %1, %1" : "=r"(one), "=r"(good_one) : : "cc");
    asm volatile("rdrand %0\n sbbl %1, %1" : "=r"(two), "=r"(good_two) : : "cc");
    say("random numbers", good_one && good_two && one != two);

    // A program that asks is told of SSE2, which the converter makes the quickest code for. What it is told of is there: fxsave too.
    const Processor most = processor(0), first = processor(1);
    say("CPUID promises nothing that is not there", most.a == 1 && first.c == 0 && first.d == 0x07808111);
    ExitProcess(failures);
}
