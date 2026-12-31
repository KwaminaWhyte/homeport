/* Runs what fuzz.py made: each instruction with the registers, flags and memory it is given, and writes down what is there
 * afterwards. Built twice: for x86-64 (Rosetta then runs the instruction itself, as real 32-bit code) and for arm64 with the
 * instruction as the converter turned it into C. */
#include <math.h>
#include <setjmp.h>
#include <signal.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/mman.h>

enum { ARENA = 0x20001000, ARENA_SIZE = 0x1000, PAGE = 0x20000000, PAGE_SIZE_ = 0x4000 }; /* memory the instructions may change */
enum { FLAGS_SEEN = 0xcc5 }; /* carry, parity, zero, sign, direction, overflow */

typedef struct Input {
    uint32_t test, regs[8] /* eax ecx edx ebx esp ebp esi edi */, flags, mxcsr, fcw, top, mmx;
    uint64_t x[8][2], st[8] /* doubles, or the MMX registers */;
    uint32_t patch_at, codes; /* codes: the x87 status word's condition bits */
    uint8_t patch[112];
    uint32_t wide, room;
    uint64_t up[8][2]; /* the upper halves of the AVX registers, when wide */
} Input;
typedef struct Output {
    uint32_t fault, regs[8], flags, fsw /* and the control word above it */, changes;
    uint64_t x[8][2], st[8], up[8][2];
} Output;
#define EMPTY 0x7ff8dead00000000ull /* a place on the x87 stack with nothing in it */

static uint8_t start_memory[ARENA_SIZE];
static sigjmp_buf back;
static void fault(int number, siginfo_t *info, void *place) { (void)info, (void)place; siglongjmp(back, number); }

#ifdef __x86_64__
#include <architecture/i386/table.h>
#include <i386/user_ldt.h>

enum { CODE = 0x10000000, SHARED = 0x30000000, CODE_SELECTOR = 16 << 3 | 7, DATA_SELECTOR = 17 << 3 | 7 };
#define MEMORY ((uint8_t *)(uintptr_t)ARENA)
/* What the 32-bit code around each instruction uses. fuzz.py writes that code and knows these places. */
typedef struct Shared {
    uint8_t before[512], after[512]; /* fxrstor and fxsave */
    uint32_t regs[8], out[8], flags, target, stack, mxcsr, flags_out, room[7];
    uint64_t mm[8], up[8][2];
} Shared;
#define S ((Shared *)(uintptr_t)SHARED)
static struct __attribute__((packed)) { uint32_t offset; uint16_t selector; } entry = {CODE, CODE_SELECTOR}; /* CODE + 0x200 with MMX registers, + 0x400 with AVX's */
static uint64_t kept_stack, kept_frame;

static void selector(int index, uint32_t type)
{
    union ldt_entry e = {0};
    e.code.limit00 = 0xffff, e.code.limit16 = 0xf, e.code.type = type, e.code.dpl = 3, e.code.present = 1, e.code.opsz = 1, e.code.granular = 1;
    if (i386_set_ldt(index, &e, 1) < 0) perror("i386_set_ldt"), exit(3);
}
static void prepare(const char *folder)
{
    char path[1024];
    if (mmap((void *)CODE, 0x1000000, PROT_READ | PROT_WRITE, MAP_FIXED | MAP_PRIVATE | MAP_ANON, -1, 0) == MAP_FAILED ||
        mmap((void *)PAGE, PAGE_SIZE_, PROT_READ | PROT_WRITE, MAP_FIXED | MAP_PRIVATE | MAP_ANON, -1, 0) == MAP_FAILED ||
        mmap((void *)SHARED, 0x10000, PROT_READ | PROT_WRITE, MAP_FIXED | MAP_PRIVATE | MAP_ANON, -1, 0) == MAP_FAILED) perror("mmap"), exit(3);
    snprintf(path, sizeof path, "%s/code.bin", folder);
    FILE *f = fopen(path, "rb");
    if (!f || !fread((void *)CODE, 1, 0x1000000, f)) perror(path), exit(3);
    fclose(f);
    mprotect((void *)CODE, 0x1000000, PROT_READ | PROT_EXEC);
    selector(16, DESC_CODE_READ), selector(17, DESC_DATA_WRITE);
}
static void run(const Input *in, Output *out)
{
    memset(S, 0, sizeof *S);
    memcpy(S->regs, in->regs, 32);
    S->flags = in->flags | 0x202, S->target = CODE + 0x1000 + in->test * 64, S->stack = SHARED + 0x8000;
    S->mxcsr = 0x1f80;
    memcpy(S->before, &in->fcw, 2);
    memcpy(S->before + 24, &in->mxcsr, 4);
    memcpy(S->before + 160, in->x, 128);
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
    memcpy(S->up, in->up, 128);
    entry.offset = in->wide ? CODE + 0x400 : in->mmx ? CODE + 0x200 : CODE;
    __asm__ volatile("mov %%ds, %%r12d\n mov %%es, %%r13d\n mov %%ss, %%r14d\n mov %%rsp, %0\n mov %%rbp, %4\n mov %2, %%ds\n mov %2, %%es\n mov %2, %%ss\n"
                     " mov %3, %%esp\n lcall *%1\n mov %%r14d, %%ss\n mov %0, %%rsp\n mov %4, %%rbp\n mov %%r12d, %%ds\n mov %%r13d, %%es\n"
                     : "+m"(kept_stack) : "m"(entry), "r"(DATA_SELECTOR), "r"(SHARED + 0x9000), "m"(kept_frame)
                     : "rax", "rcx", "rdx", "rbx", "rsi", "rdi", "r12", "r13", "r14", "memory", "cc");
    memcpy(out->regs, S->out, 32);
    out->flags = S->flags_out;
    memcpy(out->x, S->after + 160, 128);
    memcpy(out->up, S->up, 128);
    uint16_t fsw;
    memcpy(&fsw, S->after + 2, 2);
    uint16_t fcw;
    memcpy(&fcw, S->after, 2);
    out->fsw = fsw | (uint32_t)fcw << 16;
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
#include "guest.h"
#define MEMORY (GUEST_MEMORY + ARENA)
static Cpu cpu;
static uint64_t no_uppers[8][2];
__attribute__((weak)) uint64_t (*guest_uppers(const Cpu *c))[2] { return (void)c, no_uppers; } /* newer.c has its own, when an instruction needs it */
#ifdef INTERPRETER /* each test runs in convert/runtime/interpret.c. It ends with a jump out of the code */
#include "runtime.h"
#include <stdarg.h>
enum { CODE = 0x10000000, CODE_SIZE = 0x1000000 };
void guest_stop(const char *format, ...) { (void)format; siglongjmp(back, SIGILL); }
bool guest_may_step(uint32_t a) { return a >= CODE + 0x1000 && a < CODE + CODE_SIZE; }
bool guest_can_call(uint32_t a) { return !guest_may_step(a); }
bool guest_is_copy(uint32_t a) { (void)a; return false; }
void call_guest(Cpu *c, uint32_t a) { (void)c, (void)a; }
void guest_fault_at(Cpu *c, uint32_t code, uint32_t place) { (void)c, (void)code, (void)place; siglongjmp(back, SIGFPE); }
#else
extern void (*const tests[])(Cpu *c);
void call_guest(Cpu *c, uint32_t a) { (void)c, (void)a; siglongjmp(back, SIGILL); }
#endif
void missing(Cpu *c, uint32_t a) { (void)c, (void)a; siglongjmp(back, SIGILL); }
void unsupported(uint32_t a, const char *what) { (void)a, (void)what; siglongjmp(back, SIGILL); }
void guest_resume(Cpu *c, uint32_t entry, uint32_t expected, uint32_t slot) { (void)c, (void)entry, (void)expected, (void)slot; }
void guest_slice(Cpu *c) { c->budget = 1 << 30; }
void guest_pause(Cpu *c) { c->pauses = 0; }
void guest_fault(Cpu *c, uint32_t code) { (void)c, (void)code; siglongjmp(back, SIGFPE); }
void guest_end(uint32_t why) { (void)why; } /* each test ends with int 0x29: the only end that touches nothing else */
uint64_t guest_ticks(void) { return 0; }

static void prepare(const char *folder)
{
    (void)folder;
    if (mmap(GUEST_MEMORY + PAGE, PAGE_SIZE_, PROT_READ | PROT_WRITE, MAP_FIXED | MAP_PRIVATE | MAP_ANON, -1, 0) == MAP_FAILED) perror("mmap"), exit(3);
#ifdef INTERPRETER
    char path[1024];
    if (mmap(GUEST_MEMORY + CODE, CODE_SIZE, PROT_READ | PROT_WRITE, MAP_FIXED | MAP_PRIVATE | MAP_ANON, -1, 0) == MAP_FAILED) perror("mmap"), exit(3);
    snprintf(path, sizeof path, "%s/code.bin", folder);
    FILE *f = fopen(path, "rb");
    if (!f || !fread(GUEST_MEMORY + CODE, 1, CODE_SIZE, f)) perror(path), exit(3);
    fclose(f);
#endif
}
static void run(const Input *in, Output *out)
{
    Cpu *c = &cpu;
    memset(c, 0, sizeof *c);
    memcpy(&c->eax, in->regs, 32);
    uint32_t v = in->flags;
    c->cf = v & 1, c->pr = v >> 2 & 1 ? 0 : 1, c->zf = v >> 6 & 1, c->sf = v >> 7 & 1, c->df = v >> 10 & 1, c->of = v >> 11 & 1;
    c->top = in->top, c->fsw = in->codes, c->fcw = in->fcw, c->mxcsr = in->mxcsr, c->budget = 1 << 30;
    memcpy(c->x, in->x, 128);
    memcpy(guest_uppers(c), in->up, 128);
    if (in->mmx) memcpy(c->mm, in->st, 64);
    else for (uint32_t i = 0; i < 8; ++i) memcpy(&c->st[(c->top + i) & 7], &in->st[i], 8);
#ifdef INTERPRETER
    guest_interpret(c, CODE + 0x1000 + in->test * 64);
#else
    tests[in->test](c);
#endif
    memcpy(out->regs, &c->eax, 32);
    uint32_t cf = c->cf, zf = c->zf, sf = c->sf, df = c->df, of = c->of, pr = c->pr;
    out->flags = FLAGS;
    out->fsw = FSW | c->fcw << 16;
    memcpy(out->x, c->x, 128);
    memcpy(out->up, guest_uppers(c), 128);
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
