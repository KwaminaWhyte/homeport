// A 32-bit Windows program that manages its own memory and handles its own faults, as games' allocators, debuggers and
// copy checks do. Ranges are 16 KB or more: the Mac cannot protect less. Its exit code is the number of failures.
#include "report.h"

API char *__stdcall VirtualAlloc(void *, u32, u32, u32);
API int __stdcall VirtualFree(void *, u32, u32);
API int __stdcall VirtualProtect(void *, u32, u32, u32 *);
struct Information { char *base, *block; u32 block_protect, size, state, protect, type; };
API u32 __stdcall VirtualQuery(const void *, Information *, u32);
API int __stdcall IsBadReadPtr(const void *, u32);
API int __stdcall IsBadWritePtr(void *, u32);
API HANDLE __stdcall GetProcessHeap();
API char *__stdcall HeapAlloc(HANDLE, u32, u32);
API int __stdcall HeapFree(HANDLE, u32, void *);
API u32 __stdcall HeapSize(HANDLE, u32, const void *);

struct Context { u32 flags, debug[6], floats[28], gs, fs, es, ds, edi, esi, ebx, edx, ecx, eax, ebp, eip, cs, eflags, esp, ss; unsigned char extended[512]; };
struct Pointers { Record *record; Context *context; };
typedef int(__stdcall *Handler)(Pointers *);
API void *__stdcall AddVectoredExceptionHandler(u32, Handler);
API u32 __stdcall RemoveVectoredExceptionHandler(void *);
API void *__stdcall AddVectoredContinueHandler(u32, Handler);
API u32 __stdcall RemoveVectoredContinueHandler(void *);

enum : u32 { COMMIT = 0x1000, RESERVE = 0x2000, DECOMMIT = 0x4000, RELEASE = 0x8000, FREE = 0x10000, PRIVATE = 0x20000, IMAGE = 0x1000000,
             NO_ACCESS = 1, READ_ONLY = 2, READ_WRITE = 4, RUN_READ = 0x20, GUARD = 0x100, PAGE = 0x1000, HOST = 0x4000,
             ACCESS = 0xc0000005, GUARD_HIT = 0x80000001, OVERFLOWED = 0xc00000fd, CANNOT_CONTINUE = 0xc0000025, INVALID_PARAMETER = 87, INVALID_ADDRESS = 487 };
#define NOINLINE __declspec(noinline)

static Record seen;
static int keep(Pointers *p, int answer) { seen = *p->record; return answer; }
NOINLINE static void nothing() { static volatile int n; n = n + 1; }
NOINLINE static void poke(volatile char *p, char value) { *p = value; }
NOINLINE static char peek(volatile char *p) { return *p; }
// The code of the exception that a write or a read causes, or 0.
NOINLINE static u32 try_write(char *p, char value)
{
    __try {
        nothing();
        poke(p, value);
        nothing();
    } __except (keep((Pointers *)_exception_info(), 1)) {
        return seen.code;
    }
    return 0;
}
NOINLINE static u32 try_read(char *p)
{
    __try {
        nothing();
        peek(p);
        nothing();
    } __except (keep((Pointers *)_exception_info(), 1)) {
        return seen.code;
    }
    return 0;
}
static Information about(const void *p)
{
    Information i = {};
    VirtualQuery(p, &i, sizeof i);
    return i;
}

static void blocks()
{
    char *p = VirtualAlloc(nullptr, 0x50001, RESERVE, READ_WRITE);
    Information i = about(p + 0x2345);
    say("reserve", p && !((u32)p & 0xffff) && i.base == p + 0x2000 && i.block == p && i.size == 0x51000 - 0x2000 && i.state == RESERVE && i.protect == 0
        && i.block_protect == READ_WRITE && i.type == PRIVATE);
    say("reserved memory cannot be used", try_read(p) == ACCESS && IsBadReadPtr(p, 1));
    say("commit part of it", VirtualAlloc(p + HOST + 5, HOST, COMMIT, READ_WRITE) == p + HOST);
    i = about(p + HOST);
    say("the part is five pages", i.base == p + HOST && i.block == p && i.size == HOST + PAGE && i.state == COMMIT && i.protect == READ_WRITE);
    say("it starts as zeros", peek(p + HOST) == 0 && !try_write(p + HOST, 7) && peek(p + HOST) == 7);
    say("committing again keeps it", VirtualAlloc(p, 0x50001, COMMIT, READ_WRITE) == p && peek(p + HOST) == 7);
    say("decommit", VirtualFree(p + HOST, HOST, DECOMMIT) && about(p + HOST).state == RESERVE && try_read(p + HOST) == ACCESS && !try_read(p));
    say("and commit gives zeros", VirtualAlloc(p + HOST, HOST, COMMIT, READ_WRITE) && peek(p + HOST) == 0);
    poke(p + 2 * PAGE, 9);
    say("a single page too", VirtualFree(p + 2 * PAGE, PAGE, DECOMMIT) && about(p + 2 * PAGE).size == PAGE && VirtualAlloc(p + 2 * PAGE, PAGE, COMMIT, READ_WRITE) && peek(p + 2 * PAGE) == 0);

    say("no commit past the end", !VirtualAlloc(p + 0x50000, 2 * PAGE, COMMIT, READ_WRITE) && GetLastError() == INVALID_ADDRESS);
    say("no block on top of another", !VirtualAlloc(p + 0x10000, PAGE, RESERVE, READ_WRITE) && GetLastError() == INVALID_ADDRESS);
    say("no size", !VirtualAlloc(nullptr, 0, COMMIT, READ_WRITE) && GetLastError() == INVALID_PARAMETER);
    say("no protection", !VirtualAlloc(nullptr, PAGE, COMMIT, 0) && GetLastError() == INVALID_PARAMETER);
    say("release takes no size", !VirtualFree(p, PAGE, RELEASE) && GetLastError() == INVALID_PARAMETER);
    say("release takes the start", !VirtualFree(p + 0x10000, 0, RELEASE) && GetLastError() == INVALID_ADDRESS);
    say("release", VirtualFree(p, 0, RELEASE) && about(p).state == FREE && try_read(p) == ACCESS);
    say("only once", !VirtualFree(p, 0, RELEASE) && GetLastError() == INVALID_ADDRESS);
    char *again = VirtualAlloc(p, 0x20000, RESERVE | COMMIT, READ_WRITE);
    say("a place that is free can be asked for", again == p && !try_write(p + 0x1ffff, 1));
    VirtualFree(p, 0, RELEASE);

    // 4 GB in all, which only fits when memory is really given back.
    bool good = true;
    for (int n = 0; n < 64 && good; ++n) {
        char *big = VirtualAlloc(nullptr, 64 << 20, COMMIT, READ_WRITE);
        good = big && !peek(big) && !peek(big + (64 << 20) - 1);
        if (good) poke(big, 1), poke(big + (64 << 20) - 1, 1), good = VirtualFree(big, 0, RELEASE);
    }
    say("64 MB, 64 times", good);
    HANDLE heap = GetProcessHeap();
    for (int n = 0; n < 32 && good; ++n) {
        char *big = HeapAlloc(heap, 0, 150 << 20);
        good = big && HeapSize(heap, 0, big) == 150 << 20;
        if (good) poke(big + (150 << 20) - 1, 1), good = HeapFree(heap, 0, big);
    }
    say("150 MB from the heap, 32 times", good);
}

static const char words[] = "read only";
static void protection()
{
    u32 old = 0;
    char *p = VirtualAlloc(nullptr, 0x20000, COMMIT, READ_WRITE);
    poke(p + HOST, 5);
    say("make some read-only", VirtualProtect(p + HOST, HOST, READ_ONLY, &old) && old == READ_WRITE);
    Information i = about(p + HOST);
    say("and ask", i.size == HOST && i.protect == READ_ONLY && i.block_protect == READ_WRITE && about(p).size == HOST);
    say("it can be read", !try_read(p + HOST) && peek(p + HOST) == 5 && !IsBadReadPtr(p, 0x20000));
    say("not written", try_write(p + HOST + 12, 6) == ACCESS && IsBadWritePtr(p, 0x20000));
    say("the record says so", seen.count == 2 && seen.info[0] == 1 && seen.info[1] == (u32)p + HOST + 12 && seen.address);
    say("the pages beside it can be", !try_write(p + HOST - 1, 6) && !try_write(p + 2 * HOST, 6));
    say("no access", VirtualProtect(p + HOST, HOST, NO_ACCESS, &old) && old == READ_ONLY && try_read(p + HOST) == ACCESS && seen.info[0] == 0);
    say("back again", VirtualProtect(p + HOST, HOST, READ_WRITE, &old) && old == NO_ACCESS && !try_write(p + HOST, 6) && peek(p + HOST) == 6);
    VirtualProtect(p + HOST, HOST, NO_ACCESS, &old);
    VirtualQuery(p, (Information *)(p + HOST), sizeof(Information)); // Windows refuses; the kit is let through, as its own copies back must be
    say("a Windows call that is given a protected place does not end the program", VirtualProtect(p + HOST, HOST, READ_WRITE, &old) && old == NO_ACCESS);
    say("a place for the old one is needed", !VirtualProtect(p, PAGE, READ_WRITE, nullptr) && GetLastError() == 998);
    VirtualFree(p + HOST, HOST, DECOMMIT);
    say("only committed pages", !VirtualProtect(p, 0x20000, READ_ONLY, &old) && GetLastError() == INVALID_ADDRESS);

    say("a guard page", VirtualProtect(p, HOST, READ_WRITE | GUARD, &old) && about(p).protect == (READ_WRITE | GUARD));
    say("goes off once", try_write(p, 8) == GUARD_HIT && seen.info[1] == (u32)p && !try_write(p, 8) && peek(p) == 8 && about(p).protect == READ_WRITE);
    VirtualFree(p, 0, RELEASE);

    i = about((void *)about);
    say("the program's code", i.type == IMAGE && i.protect == RUN_READ && i.state == COMMIT && i.block[0] == 'M' && i.block[1] == 'Z');
    say("its constants", about(words).protect == READ_ONLY && IsBadWritePtr((void *)words, 1) && !IsBadReadPtr(words, sizeof words));
    say("its variables", about(&seen).type == IMAGE && !IsBadWritePtr(&seen, sizeof seen));
    say("its code can be opened up", VirtualProtect((void *)about, 1, 0x40, &old) && old == RUN_READ && VirtualProtect((void *)about, 1, old, &old) && old == 0x40);
    int regions = 0;
    bool code = false, stack = false;
    for (char *at = nullptr; VirtualQuery(at, &i, sizeof i) && regions < 10000; at = i.base + i.size, ++regions) {
        code |= (char *)about >= i.base && (char *)about < i.base + i.size && i.type == IMAGE;
        stack |= (char *)&i >= i.base && (char *)&i < i.base + i.size && i.state == COMMIT;
    }
    say("a walk through everything", regions > 5 && regions < 10000 && code && stack);
}

// Memory that is committed as it is used.
static char *arena;
static int commits;
static int commit_on_use(Pointers *p)
{
    if (p->record->code != ACCESS || p->record->info[1] - (u32)arena >= 0x100000) return 0;
    ++commits;
    return VirtualAlloc((void *)p->record->info[1], 1, COMMIT, READ_WRITE) ? -1 : 0;
}
NOINLINE static u32 fill_arena()
{
    u32 sum = 0;
    __try {
        nothing();
        for (u32 i = 0; i < 0x100000; i += 512) poke(arena + i, (char)(i >> 9));
        for (u32 i = 0; i < 0x100000; i += 512) sum += peek(arena + i) == (char)(i >> 9);
        nothing();
    } __except (commit_on_use((Pointers *)_exception_info())) {
        return 0;
    }
    return sum;
}

static char order[16];
static int steps;
static void step(char c) { if (steps < 15) order[steps++] = c; order[steps] = 0; }
static bool order_is(const char *expected)
{
    bool same = true;
    for (int i = 0; i <= steps; ++i) same &= order[i] == expected[i];
    steps = 0;
    return same;
}
static int __stdcall first(Pointers *) { step('1'); return 0; }
static int __stdcall second(Pointers *p) { step('2'); return p->record->code == 0xe0000002 ? -1 : 0; }
static int __stdcall continued(Pointers *) { step('c'); return 0; }
NOINLINE static int raise(u32 code, u32 flags, int answer)
{
    __try {
        RaiseException(code, flags, 0, nullptr);
    } __except (step('f'), keep((Pointers *)_exception_info(), answer)) {
        return 1;
    }
    return 2;
}

static int __stdcall change_registers(Pointers *p)
{
    if (p->record->code != 0xe0000003) return 0;
    p->context->esi += 5;
    float *x1 = (float *)(p->context->extended + 160 + 16);
    x1[0] *= 2;
    return -1;
}
NOINLINE static u32 raise_with_registers(float *number)
{
    u32 result;
    float value = 21;
    void *function = (void *)RaiseException;
    __asm {
        push esi
        mov esi, 37
        movss xmm1, value
        push 0
        push 0
        push 0
        push 0xe0000003
        call function
        mov result, esi
        movss value, xmm1
        pop esi
    }
    *number = value;
    return result;
}

extern "C" int __cdecl set_jump(u32 *) __attribute__((returns_twice));
extern "C" __declspec(noreturn) void __cdecl long_jump(u32 *, int);
static u32 place[16];
static void __cdecl escape() { long_jump(place, 66); }
static int __stdcall send_elsewhere(Pointers *p)
{
    if (p->record->code != ACCESS) return 0;
    p->context->eip = (u32)escape;
    return -1;
}
NOINLINE static int fault_elsewhere()
{
    int n = set_jump(place);
    if (!n) peek((char *)16);
    return n;
}

static void vectored()
{
    void *b = AddVectoredExceptionHandler(0, second), *a = AddVectoredExceptionHandler(1, first), *k = AddVectoredContinueHandler(0, continued);
    say("two handlers, then the frame's", raise(0xe0000001, 0, 1) == 1 && order_is("12f"));
    say("the second carries on", raise(0xe0000002, 0, 1) == 2 && order_is("12c"));
    say("the frame's carries on", raise(0xe0000001, 0, -1) == 2 && order_is("12fc"));
    say("removed", RemoveVectoredExceptionHandler(a) && !RemoveVectoredExceptionHandler(a) && raise(0xe0000001, 0, 1) == 1 && order_is("2f"));
    say("all removed", RemoveVectoredExceptionHandler(b) && RemoveVectoredContinueHandler(k) && raise(0xe0000001, 0, -1) == 2 && order_is("f"));

    void *changes = AddVectoredExceptionHandler(1, change_registers);
    float number = 0;
    say("registers that a handler changed", raise_with_registers(&number) == 42 && number == 42);
    RemoveVectoredExceptionHandler(changes);
    void *sends = AddVectoredExceptionHandler(1, send_elsewhere);
    say("a fault sent to another function", fault_elsewhere() == 66);
    RemoveVectoredExceptionHandler(sends);
}

NOINLINE static int final_exception()
{
    volatile int second_time = 0;
    __try {
        RaiseException(0xe0000004, 1, 0, nullptr);
    } __except (keep((Pointers *)_exception_info(), second_time++ ? 1 : -1)) {
        return seen.code == CANNOT_CONTINUE && seen.next && seen.next->code == 0xe0000004;
    }
    return 0;
}

#pragma clang diagnostic ignored "-Winfinite-recursion"
NOINLINE static int deeper(int n)
{
    volatile char room[1000];
    room[n % 1000] = 1;
    return deeper(n + 1) + room[(n + 1) % 1000];
}
NOINLINE static u32 use_up_stack()
{
    __try {
        nothing();
        deeper(0);
    } __except (keep((Pointers *)_exception_info(), 1)) {
        return seen.code;
    }
    return 0;
}
static u32 __stdcall use_up_stack_in_thread(void *) { return use_up_stack() == OVERFLOWED && use_up_stack() == OVERFLOWED; }

extern "C" void __stdcall start()
{
    blocks();
    protection();
    arena = VirtualAlloc(nullptr, 0x100000, RESERVE, READ_WRITE);
    say("commit on use", fill_arena() == 2048 && commits >= 0x100000 / HOST && commits <= 0x100000 / PAGE);
    vectored();
    say("one that cannot carry on", final_exception());
    say("a stack used up", use_up_stack() == OVERFLOWED && use_up_stack() == OVERFLOWED);
    HANDLE thread = CreateThread(nullptr, 0, use_up_stack_in_thread, nullptr, 0, nullptr);
    u32 code = 0;
    WaitForSingleObject(thread, FOREVER);
    GetExitCodeThread(thread, &code);
    say("a thread's stack used up", code == 1);
    ExitProcess(failures);
}
