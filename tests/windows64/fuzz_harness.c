/* Runs what fuzz.py made, as tests/windows/fuzz_harness.c does for 32-bit code: each instruction with the registers, flags and
 * memory it is given, and writes down what is there afterwards. Built twice: for x86-64, where Rosetta runs the instruction
 * itself, and for arm64 with the instruction as the converter turned it into C. */
#include <setjmp.h>
#include <signal.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/mman.h>

#define CODE 0x200010000000ull
#define PAGE 0x200020000000ull
#define ARENA (PAGE + 0x1000) /* memory the instructions may change */
enum { ARENA_SIZE = 0x1000, PAGE_SIZE_ = 0x4000, CODE_SIZE = 0x2000000 };
enum { FLAGS_SEEN = 0xcc5 }; /* carry, parity, zero, sign, direction, overflow */
#define MEMORY ((uint8_t *)ARENA)

typedef struct Input {
    uint32_t test, flags, mxcsr, fcw, top, mmx, wide /* AVX: use the upper halves */, codes /* the x87 status word's condition bits */;
    uint64_t regs[16] /* as the processor numbers them */, x[16][2], up[16][2], st[8] /* doubles, or the MMX registers */, patch_at;
    uint8_t patch[64];
} Input;
typedef struct Output {
    uint32_t fault, flags, fsw, changes;
    uint64_t regs[16], x[16][2], up[16][2], st[8];
} Output;
#define EMPTY 0x7ff8dead00000000ull /* a place on the x87 stack with nothing in it */

static uint8_t start_memory[ARENA_SIZE];
static sigjmp_buf back;
static void fault(int number, siginfo_t *info, void *place) { (void)info, (void)place; siglongjmp(back, number); }

#ifdef __x86_64__
/* What the code around each instruction uses. The numbers are its places, for the assembler. */
struct Shared {
    uint8_t before[512], after[512]; /* fxrstor and fxsave */
    uint64_t regs[16] /* 1024 */, out[16] /* 1152 */, flags /* 1280 */, target, flags_out, host /* 1304 */;
    uint32_t mxcsr /* 1312 */, mmx, wide, room[5];
    uint64_t mm[8] /* 1344 */, up[16][2] /* 1408 */, up_out[16][2] /* 1664 */;
} __attribute__((aligned(64))) shared;
_Static_assert(offsetof(struct Shared, out) == 1152 && offsetof(struct Shared, host) == 1304 && offsetof(struct Shared, mm) == 1344 &&
               offsetof(struct Shared, up_out) == 1664, "the assembler below has these places");
void enter(void), leave(void);
#define EACH(X) X(rax, 0) X(rcx, 8) X(rdx, 16) X(rbx, 24) X(rsp, 32) X(rbp, 40) X(rsi, 48) X(rdi, 56) \
    X(r8, 64) X(r9, 72) X(r10, 80) X(r11, 88) X(r12, 96) X(r13, 104) X(r14, 112) X(r15, 120)
#define EACH8(X) X(0, 0) X(1, 8) X(2, 16) X(3, 24) X(4, 32) X(5, 40) X(6, 48) X(7, 56)
#define EACH16(X) X(0, 0) X(1, 16) X(2, 32) X(3, 48) X(4, 64) X(5, 80) X(6, 96) X(7, 112) \
    X(8, 128) X(9, 144) X(10, 160) X(11, 176) X(12, 192) X(13, 208) X(14, 224) X(15, 240)
#define LOAD(r, at) "movq _shared+1024+" #at "(%rip), %" #r "\n"
#define STORE(r, at) "movq %" #r ", _shared+1152+" #at "(%rip)\n"
#define LOAD_MM(n, at) "movq _shared+1344+" #at "(%rip), %mm" #n "\n"
#define STORE_MM(n, at) "movq %mm" #n ", _shared+1344+" #at "(%rip)\n"
#define LOAD_UP(n, at) "vinsertf128 $1, _shared+1408+" #at "(%rip), %ymm" #n ", %ymm" #n "\n"
#define STORE_UP(n, at) "vextractf128 $1, %ymm" #n ", _shared+1664+" #at "(%rip)\n"
__asm__(".text\n.globl _enter, _leave\n.p2align 4\n"
        "_enter:\n pushq %rbx\n pushq %rbp\n pushq %r12\n pushq %r13\n pushq %r14\n pushq %r15\n movq %rsp, _shared+1304(%rip)\n fxrstor _shared(%rip)\n"
        " testl $1, _shared+1316(%rip)\n je 1f\n" EACH8(LOAD_MM)
        "1: testl $1, _shared+1320(%rip)\n je 1f\n" EACH16(LOAD_UP)
        "1: pushq _shared+1280(%rip)\n popfq\n" EACH(LOAD) " jmpq *_shared+1288(%rip)\n"
        "_leave:\n" EACH(STORE) " movq _shared+1304(%rip), %rsp\n pushfq\n popq _shared+1296(%rip)\n cld\n fxsave _shared+512(%rip)\n"
        " testl $1, _shared+1316(%rip)\n je 1f\n" EACH8(STORE_MM)
        "1: testl $1, _shared+1320(%rip)\n je 1f\n" EACH16(STORE_UP) " vzeroupper\n"
        "1: fninit\n ldmxcsr _shared+1312(%rip)\n popq %r15\n popq %r14\n popq %r13\n popq %r12\n popq %rbp\n popq %rbx\n retq\n");

static void prepare(const char *folder)
{
    char path[1024];
    if (mmap((void *)CODE, CODE_SIZE, PROT_READ | PROT_WRITE, MAP_FIXED | MAP_PRIVATE | MAP_ANON, -1, 0) == MAP_FAILED) perror("mmap"), exit(3);
    snprintf(path, sizeof path, "%s/code.bin", folder);
    FILE *f = fopen(path, "rb");
    if (!f || !fread((void *)CODE, 1, CODE_SIZE, f)) perror(path), exit(3);
    fclose(f);
    *(void (**)(void))CODE = leave; /* where every test jumps to when it is done */
    mprotect((void *)CODE, CODE_SIZE, PROT_READ | PROT_EXEC);
}
static void run(const Input *in, Output *out)
{
    struct Shared *S = &shared;
    memset(S, 0, sizeof *S);
    memcpy(S->regs, in->regs, 128);
    S->flags = in->flags | 0x202, S->target = CODE + 0x1000 + in->test * 64, S->mxcsr = 0x1f80, S->mmx = in->mmx, S->wide = in->wide;
    memcpy(S->before, &in->fcw, 2);
    memcpy(S->before + 24, &in->mxcsr, 4);
    memcpy(S->before + 160, in->x, 256);
    memcpy(S->up, in->up, 256);
    uint16_t top = (uint16_t)(in->mmx ? 0 : in->top << 11 | in->codes);
    memcpy(S->before + 2, &top, 2);
    for (int i = 0; i < 8; ++i) { /* registers are saved from the top of the stack, their "in use" bits by their own numbers */
        double number;
        memcpy(&number, &in->st[i], 8);
        long double wide = number;
        if (in->mmx) continue;
        memcpy(S->before + 32 + 16 * i, &wide, 10);
        if (in->st[i] != EMPTY) S->before[4] |= (uint8_t)(1 << ((in->top + (uint32_t)i) & 7));
    }
    memcpy(S->mm, in->st, 64);
    enter();
    memcpy(out->regs, S->out, 128);
    out->flags = (uint32_t)S->flags_out;
    memcpy(out->x, S->after + 160, 256);
    memcpy(out->up, S->up_out, 256);
    uint16_t fsw;
    memcpy(&fsw, S->after + 2, 2);
    out->fsw = fsw;
    for (int i = 0; i < 8; ++i) {
        long double wide = 0;
        memcpy(&wide, S->after + 32 + 16 * i, 10);
        double number = (double)wide;
        if (in->mmx) out->st[i] = S->mm[i];
        else if (S->after[4] >> ((fsw >> 11) + i & 7) & 1) memcpy(&out->st[i], &number, 8);
        else out->st[i] = EMPTY;
    }
}
#else
#include "guest64.h"
static Cpu64 cpu;
void guest_fault64(Cpu64 *c, uint32_t code) { (void)c, (void)code; siglongjmp(back, SIGFPE); }
#ifdef INTERPRETER /* each test runs in convert/runtime64/interpret64.c. It ends with a jump out of the code */
#include "runtime64.h"
void guest_stop64(const char *format, ...) { (void)format; siglongjmp(back, SIGILL); }
bool guest_may_step64(uint64_t a) { return a - CODE < CODE_SIZE; }
bool guest_can_call64(uint64_t a) { return a - CODE >= CODE_SIZE; }
void call_guest64(Cpu64 *c, uint64_t a) { (void)c, (void)a; }
void guest_resume64(Cpu64 *c, uint64_t entry, uint64_t expected, uint64_t slot) { (void)c, (void)entry, (void)expected, (void)slot; }
void guest_slice64(Cpu64 *c) { c->budget = 1 << 30; }
void guest_fault_at64(Cpu64 *c, uint32_t code, uint64_t place) { (void)c, (void)code, (void)place; siglongjmp(back, SIGFPE); }
static void prepare(const char *folder)
{
    char path[1024];
    if (mmap((void *)CODE, CODE_SIZE, PROT_READ | PROT_WRITE, MAP_FIXED | MAP_PRIVATE | MAP_ANON, -1, 0) == MAP_FAILED) perror("mmap"), exit(3);
    snprintf(path, sizeof path, "%s/code.bin", folder);
    FILE *f = fopen(path, "rb");
    if (!f || !fread((void *)CODE, 1, CODE_SIZE, f)) perror(path), exit(3);
    fclose(f);
    *(uint64_t *)CODE = 0x10; /* where every test jumps to when it is done */
}
#else
extern void (*const tests[])(Cpu64 *c);
static void prepare(const char *folder) { (void)folder; }
#endif
static void run(const Input *in, Output *out)
{
    Cpu64 *c = &cpu;
    memset(c, 0, sizeof *c);
    memcpy(&c->rax, in->regs, 128);
    uint32_t v = in->flags;
    c->cf = v & 1, c->pr = v >> 2 & 1 ? 0 : 1, c->zf = v >> 6 & 1, c->sf = v >> 7 & 1, c->df = v >> 10 & 1, c->of = v >> 11 & 1;
    c->top = in->top, c->fsw = in->codes, c->fcw = in->fcw, c->mxcsr = in->mxcsr;
    memcpy(c->x, in->x, 256);
    if (in->wide) memcpy(c->up, in->up, 256);
    if (in->mmx) memcpy(c->mm, in->st, 64);
    else for (uint32_t i = 0; i < 8; ++i) memcpy(&c->st[(c->top + i) & 7], &in->st[i], 8);
#ifdef INTERPRETER
    guest_interpret64(c, CODE + 0x1000 + in->test * 64);
#else
    tests[in->test](c);
#endif
    memcpy(out->regs, &c->rax, 128);
    uint32_t cf = c->cf, zf = c->zf, sf = c->sf, df = c->df, of = c->of, pr = c->pr;
    out->flags = FLAGS;
    out->fsw = FSW;
    memcpy(out->x, c->x, 256);
    memcpy(out->up, c->up, 256);
    if (in->mmx) memcpy(out->st, c->mm, 64);
    else for (uint32_t i = 0; i < 8; ++i) memcpy(&out->st[i], &c->st[(c->top + i) & 7], 8);
}
#endif

/* harness folder: reads inputs.bin there and writes to its output. */
int main(int argc, char **argv)
{
    char path[1024];
    if (argc < 2) return 2;
    snprintf(path, sizeof path, "%s/inputs.bin", argv[1]);
    FILE *f = fopen(path, "rb");
    if (!f || fread(start_memory, 1, ARENA_SIZE, f) != ARENA_SIZE) return perror(path), 3;
    if (mmap((void *)PAGE, PAGE_SIZE_, PROT_READ | PROT_WRITE, MAP_FIXED | MAP_PRIVATE | MAP_ANON, -1, 0) == MAP_FAILED) return perror("mmap"), 3;
    prepare(argv[1]);
    static uint8_t signal_stack[65536], before[ARENA_SIZE];
    sigaltstack(&(stack_t){.ss_sp = signal_stack, .ss_size = sizeof signal_stack}, NULL);
    struct sigaction action = {.sa_sigaction = fault, .sa_flags = SA_SIGINFO | SA_ONSTACK};
    const int signals[] = {SIGFPE, SIGSEGV, SIGBUS, SIGILL, SIGTRAP};
    for (int i = 0; i < 5; ++i) sigaction(signals[i], &action, NULL);

    static Input in;
    static Output out;
    while (fread(&in, sizeof in, 1, f) == 1) {
        memcpy(before, start_memory, ARENA_SIZE);
        if (in.patch_at) memcpy(before + (in.patch_at - ARENA), in.patch, sizeof in.patch);
        memcpy(MEMORY, before, ARENA_SIZE);
        memset(&out, 0, sizeof out);
        int number = sigsetjmp(back, 1);
        if (!number) run(&in, &out);
        else memset(&out, 0, sizeof out), out.fault = number == SIGFPE ? 1 : number == SIGILL ? 3 : 2;
#ifdef __x86_64__
        static const uint32_t usual = 0x1f80;
        if (number) __asm__ volatile("cld\n fninit\n ldmxcsr %0" : : "m"(usual));
#endif
        out.flags &= FLAGS_SEEN;
        static uint32_t changes[ARENA_SIZE];
        for (uint32_t i = 0; i < ARENA_SIZE && out.fault < 2; i += 8) {
            if (!memcmp(MEMORY + i, before + i, 8)) continue;
            for (uint32_t j = i; j < i + 8; ++j) if (MEMORY[j] != before[j]) changes[out.changes++] = j << 8 | MEMORY[j];
        }
        fwrite(&out, sizeof out, 1, stdout);
        fwrite(changes, 4, out.changes, stdout);
    }
    return 0;
}
