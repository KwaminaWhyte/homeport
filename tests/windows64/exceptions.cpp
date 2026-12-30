// __try, throw and longjmp, with the tables that the compiler makes for them.
#include "report.h"

struct Record { u32 code, flags; Record *next; void *address; u32 count; u64 info[15]; };
struct Context;
struct Pointers { Record *record; Context *context; };
API void RaiseException(u32, u32, u32, const u64 *);
API void *VirtualAlloc(void *, u64, u32, u32);
API int VirtualFree(void *, u64, u32);
API void *AddVectoredExceptionHandler(u32, long (*)(Pointers *));
API u32 RemoveVectoredExceptionHandler(void *);
API void RtlCaptureContext(Context *);
API void *RtlLookupFunctionEntry(u64, u64 *, void *);
API void *RtlVirtualUnwind(u32, u64, u64, void *, Context *, void **, u64 *, void *);
API u16 RtlCaptureStackBackTrace(u32, u32, void **, u32 *);
extern "C" int _setjmp(void *) __attribute__((returns_twice));
extern "C" __declspec(noreturn) void longjmp(void *, int);
extern "C" unsigned long _exception_code();
extern "C" void *_exception_info();
extern "C" int _abnormal_termination();

static char history[200];
static u32 length;
static NOINLINE void note(char what) { if (length < 199) history[length++] = what, history[length] = 0; }
static bool was(const char *expected)
{
    const char *a = history, *b = expected;
    while (*a && *a == *b) ++a, ++b;
    bool same = !*a && !*b;
    if (!same) OutputDebugStringA("  it was "), OutputDebugStringA(history), OutputDebugStringA("\n");
    length = 0, history[0] = 0;
    return same;
}
template <class T> static NOINLINE T hide(T value) { volatile T v = value; return v; }

// -- C++ ------------------------------------------------------------------------------

struct Guard { char name; Guard(char n) : name(n) { note(n); } ~Guard() { note((char)(name - 32)); } };
static int alive;
struct Thrown {
    int value;
    Thrown(int v) : value(v) { ++alive; }
    Thrown(const Thrown &o) : value(o.value + 100) { ++alive; }
    virtual ~Thrown() { --alive; }
    virtual int what() { return value; }
};
struct Other { double pad = 1.5; virtual int other() { return 7; } virtual ~Other() {} };
struct Both : Other, Thrown { Both(int v) : Thrown(v) {} int what() override { return value * 2; } int other() override { return 9; } };
struct Virtual : virtual Thrown { int more = 3; Virtual() : Thrown(5) {} };

inline void *operator new(decltype(sizeof 0), void *place) { return place; }
static __declspec(align(16)) char room_for_one[sizeof(Both)];
static NOINLINE void thrower(int what)
{
    Guard g('x');
    switch (what) {
    case 1: throw 42;
    case 2: throw Thrown(7);
    case 3: throw Both(8);
    case 4: throw "text";
    case 5: throw 2.5;
    case 6: throw new (room_for_one) Both(3);
    case 7: throw Virtual();
    case 8: throw 1ll << 40;
    }
    note('n');
}
static NOINLINE int catcher(int what)
{
    Guard g('a');
    try {
        Guard inner('b');
        thrower(what);
        note('-');
        return 0;
    } catch (int v) { note('i'); return v;
    } catch (const char *t) { note('t'); return t[1];
    } catch (Other *o) { note('p'); return o->other();
    } catch (Thrown &t) { note('r'); return t.what();
    } catch (double d) { note('d'); return (int)(d * 4);
    } catch (...) { note('.'); return -1; }
}
static NOINLINE int by_value(int what)
{
    try { thrower(what); } catch (Thrown t) { return t.what() + alive * 1000; }
    return 0;
}
static NOINLINE int again(int what)
{
    try {
        Guard g('c');
        try { thrower(what); }
        catch (Thrown &t) { Guard h('h'); t.value += 10; throw; }
        catch (int v) { Guard h('j'); throw Thrown(v + 1); }
    } catch (Thrown &t) { note('o'); return t.value; }
    return 0;
}
static NOINLINE int inside(int what) // a try within a catch, then on after it
{
    int sum = 0;
    try { thrower(what); }
    catch (int v) {
        Guard g('k');
        sum += v;
        try { thrower(2); } catch (Thrown &t) { sum += t.value * 100; }
        note('m');
        try { Guard h('q'); thrower(1); } catch (int w) { sum += w * 10000; }
    }
    note('e');
    try { thrower(5); } catch (double) { sum += 1000000; }
    return sum;
}
static NOINLINE int across(int depth) // through many frames, some of them with something to destroy
{
    Guard g('z');
    volatile char room[3000];
    room[depth] = 1;
    if (!depth) throw Thrown(room[0]);
    return across(depth - 1) + room[depth];
}

static void test_cpp()
{
    say("nothing thrown", catcher(0) == 0 && was("abxnX-BA"));
    say("a number", catcher(1) == 42 && was("abxXBiA"));
    say("a class by reference", catcher(2) == 7 && was("abxXBrA") && !alive);
    say("a class with two bases", catcher(3) == 16 && was("abxXBrA") && !alive);
    say("a pointer to text", catcher(4) == 'e' && was("abxXBtA"));
    say("a double", catcher(5) == 10 && was("abxXBdA"));
    say("a pointer to a base class", catcher(6) == 9 && was("abxXBpA") && alive == 1);
    say("a virtual base class", catcher(7) == 5 && was("abxXBrA") && alive == 1);
    say("anything", catcher(8) == -1 && was("abxXB.A"));
    say("a copy of the class", by_value(2) == 107 + 3000 && alive == 1 && was("xX"));
    say("thrown again", again(2) == 17 && was("cxXhHCo") && alive == 1);
    say("another one thrown instead", again(1) == 43 && was("cxXjJCo") && alive == 1);
    say("a try within a catch block", inside(1) == 42 + 700 + 420000 + 1000000 && was("xXkxXmqxXQKexX") && alive == 1);
    int all = 0;
    for (int i = 0; i < 2000; ++i) { try { thrower(1 + (i & 1)); } catch (int v) { all += v; } catch (Thrown &t) { all += t.value; } length = 0; }
    say("two thousand times", all == 49000 && alive == 1);
    int got = 0;
    try { across(20); } catch (Thrown &t) { got = t.value; }
    say("through twenty functions", got == 1 && length == 42 && alive == 1);
    length = 0, history[0] = 0;
}

// -- __try ---------------------------------------------------------------------------------

static Record seen;
static int judge(Pointers *p, int answer)
{
    seen = *p->record;
    note('f');
    return answer;
}
static NOINLINE int read_at(volatile int *place) { return *place; }
static NOINLINE void write_at(volatile int *place) { *place = 5; }
static NOINLINE int divide(int a, int b) { return a / b; }
static NOINLINE int guarded_read(volatile int *place)
{
    __try { return read_at(place); }
    __except (judge((Pointers *)_exception_info(), 1)) { note('e'); return -(int)(_exception_code() >> 28); }
}
static NOINLINE void with_finally(volatile int *place)
{
    __try {
        __try { note('1'); write_at(place); note('2'); }
        __finally { note(_abnormal_termination() ? 'F' : 'g'); }
        note('3');
    }
    __except (judge((Pointers *)_exception_info(), 1)) { note('4'); }
    note('5');
}
static NOINLINE int passes_on(int code)
{
    int got = 0;
    __try {
        __try { RaiseException(code, 0, 0, nullptr); note('c'); }
        __except (_exception_code() == 0x111 ? 1 : 0) { note('i'); got = 1; }
    }
    __except (_exception_code() == 0x222 ? 1 : _exception_code() == 0x333 ? -1 : 0) { note('o'); got = 2; }
    return got;
}
static char *growing;
static int more_memory(Pointers *p)
{
    char *at = (char *)p->record->info[1];
    if (p->record->code != 0xc0000005 || at < growing || at >= growing + 0x100000) return 0;
    note('m');
    return VirtualAlloc((void *)((u64)at & ~0xffffull), 0x10000, 0x1000, 4) ? -1 : 0;
}
static NOINLINE int grow()
{
    int sum = 0;
    __try {
        for (int i = 0; i < 0x40000; i += 0x4000) write_at((int *)(growing + i)), sum += read_at((int *)(growing + i));
    } __except (more_memory((Pointers *)_exception_info())) { sum = -1; }
    return sum;
}
static NOINLINE int leaves_from_finally() // the second exception ends the first
{
    __try {
        __try {
            __try { RaiseException(0x111, 0, 0, nullptr); }
            __finally { note('a'); RaiseException(0x222, 0, 0, nullptr); note('-'); }
        } __finally { note('b'); }
    } __except (judge((Pointers *)_exception_info(), 1)) { note('c'); return (int)_exception_code(); }
    return 0;
}
static NOINLINE int endless(int n) { volatile char room[1000]; room[n % 1000] = 1; return endless(n + 1) + room[n % 1000]; }
static NOINLINE u32 use_up_the_stack()
{
    __try { return (u32)endless(0); }
    __except (_exception_code() == 0xc00000fd) { return _exception_code(); }
}
// Microsoft's compiler lets the __try cover the reading instruction itself.
extern "C" int inline_read(volatile int *);
__asm__(".att_syntax\n.text\n.globl inline_read\n.def inline_read; .scl 2; .type 32; .endef\n.seh_proc inline_read\ninline_read:\n"
        "pushq %rbx\n.seh_pushreg %rbx\nsubq $32, %rsp\n.seh_stackalloc 32\n.seh_endprologue\nmovl $7, %ebx\n"
        "try_begin: movl (%rcx), %eax\nmovl $8, %ebx\ntry_end: jmp try_out\ntry_except: movl $1000, %eax\naddl %ebx, %eax\n"
        "try_out: addq $32, %rsp\npopq %rbx\nretq\n.seh_handler __C_specific_handler, @except, @unwind\n.seh_handlerdata\n.long 1\n"
        ".long try_begin@IMGREL, try_end@IMGREL, 1, try_except@IMGREL\n.text\n.seh_endproc\n.intel_syntax noprefix\n");

// Microsoft's newer compilers pack the tables of a function and name another handler. Clang does not, so they are written out here.
// int packed_try(void (*back)(), int *ended) { Object o(ended); try { back(); } catch (int value) { return value + 100; } return -1; }
int packed_try(void (*)(), int *) __asm__("packed_try"); // not extern "C", which promises to throw nothing
extern "C" void packed_end(int **object) { ++**object; } // the destructor
extern "C" int __CxxFrameHandler4(...);
__asm__(".att_syntax\n.text\n.globl packed_try\n.def packed_try; .scl 2; .type 32; .endef\n.seh_proc packed_try\npacked_try:\n"
        "subq $56, %rsp\n.seh_stackalloc 56\n.seh_endprologue\nmovq %rdx, 40(%rsp)\npacked_1: callq *%rcx\nnop\npacked_2: movl $-1, %eax\n"
        "packed_out: addq $56, %rsp\nretq\npacked_wrong: movl $-2, %eax\njmp packed_out\npacked_next: movl 32(%rsp), %eax\njmp packed_out\n"
        ".seh_handler __CxxFrameHandler4, @except, @unwind\n.seh_handlerdata\n.long packed_info@IMGREL\n.text\n.seh_endproc\n"
        ".seh_proc packed_catch\npacked_catch: subq $40, %rsp\n.seh_stackalloc 40\n.seh_endprologue\naddl $100, 32(%rdx)\nmovl $1, %eax\naddq $40, %rsp\nretq\n.seh_endproc\n"
        ".section .xdata, \"dr\"\npacked_info: .byte 0x38\n.long packed_steps@IMGREL, packed_tries@IMGREL, packed_states@IMGREL\n"
        "packed_steps: .byte 3 << 1, 0, 1 << 3 | 1 << 1\n.long packed_end@IMGREL\n.byte 40 << 1, 7 << 3\n" // a step's number: how far back the next one is, and its kind
        "packed_tries: .byte 1 << 1, 0 << 1, 1 << 1, 2 << 1\n.long packed_blocks@IMGREL\n"
        "packed_blocks: .byte 1 << 1, 0x2e\n.long \"??_R0H@8\"@IMGREL\n.byte 32 << 1\n.long packed_catch@IMGREL, packed_wrong@IMGREL, packed_next@IMGREL\n"
        "packed_states: .byte 2 << 1, 15\n.long packed_1 - packed_try\n.byte 2 << 1, 15\n.long packed_2 - packed_1\n.byte 0\n.text\n.intel_syntax noprefix\n");
static void throw_number() { throw 7; }
static void throw_nothing() {}
static void test_packed()
{
    int ended = 0;
    say("packed tables: no exception", packed_try(throw_nothing, &ended) == -1 && !ended);
    say("packed tables: a destructor and a catch block", packed_try(throw_number, &ended) == 107 && ended == 1);
    int outer = 0;
    try { packed_try([] { throw 2.5; }, &ended); } catch (double value) { outer = (int)(value * 2); }
    say("packed tables: one for somebody else", outer == 5 && ended == 2);
}

// GCC and Clang for Windows: one landing place takes what a function catches, and the handler tells it in rdx which it is.
// int told_try(void (*back)()) { try { back(); } catch (...) { return rax + rdx; } return -1; }
API void RtlUnwindEx(void *, void *, void *, void *, void *, void *);
int told_try(void (*)()) __asm__("told_try");
__asm__(".att_syntax\n.text\n.globl told_try\n.def told_try; .scl 2; .type 32; .endef\n.seh_proc told_try\ntold_try:\n"
        "subq $40, %rsp\n.seh_stackalloc 40\n.seh_endprologue\ntold_1: callq *%rcx\nnop\ntold_2: movl $-1, %eax\n"
        "told_out: addq $40, %rsp\nretq\ntold_land: addl %edx, %eax\njmp told_out\n"
        ".seh_handler told_handler, @except, @unwind\n.seh_handlerdata\n.byte 0xff, 0xff, 1, 4\n" // no types, and one call in four bytes:
        ".byte told_1 - told_try, told_2 - told_1, told_land - told_try, 1\n.text\n.seh_endproc\n.intel_syntax noprefix\n");
extern "C" int told_handler(u32 *record, void *frame, void *, u64 *dispatcher)
{
    const u64 image = dispatcher[1];
    if (!(record[1] & 0x66)) { // nobody unwinds yet
        const auto *data = (const u8 *)dispatcher[7];
        RtlUnwindEx(frame, (void *)(image + *(const u32 *)dispatcher[2] + data[6]), record, (void *)1000, (void *)dispatcher[5], (void *)dispatcher[8]);
    }
    if (record[1] & 0x20) ((u64 *)dispatcher[5])[17] = 7; // EXCEPTION_TARGET_UNWIND, and Rdx of the frame that is gone back to
    return 1;
}

static long on_any(Pointers *p) { note('v'); return p->record->code == 0x444 ? -1 : 0; }

static void test_try()
{
    int fine = 6;
    say("a good pointer", guarded_read(&fine) == 6 && was(""));
    say("a bad pointer", guarded_read((int *)0x10) == -12 && was("fe") && seen.code == 0xc0000005 && seen.count == 2 && !seen.info[0] && seen.info[1] == 0x10);
    with_finally(&fine);
    say("__finally without an exception", was("12g35"));
    with_finally(nullptr);
    say("__finally on the way to __except", was("1fF45") && seen.info[0] == 1);
    say("the inner one takes it", passes_on(0x111) == 1 && was("i"));
    say("the outer one takes it", passes_on(0x222) == 2 && was("o"));
    say("a filter carries on", passes_on(0x333) == 0 && was("c"));
    say("a __try in one function", inline_read(&fine) == 5 && inline_read(nullptr) == 1007);
    int zero = 0;
    __try { hide(divide(5, hide(0))); } __except (_exception_code() == 0xc0000094) { zero = 1; }
    say("a division by zero", zero == 1);
    growing = (char *)VirtualAlloc(nullptr, 0x100000, 0x2000, 4);
    say("memory made in a filter", grow() == 16 * 5 && was("mmmm"));
    VirtualFree(growing, 0, 0x8000);
    say("an exception in __finally", leaves_from_finally() == 0x222 && was("fafbc"));
    say("a stack used up", use_up_the_stack() == 0xc00000fd);
    say("and once more", use_up_the_stack() == 0xc00000fd);
    void *handler = AddVectoredExceptionHandler(1, on_any);
    passes_on(0x444);
    say("a vectored handler carries on", was("vc"));
    say("a vectored handler looks on", passes_on(0x111) == 1 && was("vi"));
    say("it is gone", RemoveVectoredExceptionHandler(handler) && passes_on(0x111) == 1 && was("i"));
}
static NOINLINE int throw_through_try(int what) // an exception of C++ passes __finally and stops at __except
{
    __try {
        __try { thrower(what); }
        __finally { note('F'); }
    }
    __except (judge((Pointers *)_exception_info(), 1)) { return (int)(seen.code >> 24); }
    return 0;
}

// -- longjmp and the calls for walking the stack ------------------------------------------------

static __declspec(align(16)) char buffer[256];
static NOINLINE void jumps(int value) { note('j'); longjmp(buffer, value); }
static NOINLINE int jump_plain()
{
    volatile int turns = 0;
    int got = _setjmp(buffer);
    ++turns;
    if (got < 3) jumps(got + 1);
    return got * 10 + turns;
}
static NOINLINE void jump_through()
{
    __try { jumps(9); }
    __finally { note(_abnormal_termination() ? 'F' : 'g'); }
}
static NOINLINE int jump_far() { return int(_setjmp(buffer)) ? 1 : (jump_through(), 0); }

static __declspec(align(16)) u64 context[154];
static NOINLINE int walk()
{
    RtlCaptureContext((Context *)context);
    u64 &rip = context[31], image, frame;
    int count = 0;
    void *data;
    while (void *entry = RtlLookupFunctionEntry(rip, &image, nullptr)) {
        RtlVirtualUnwind(0, image, rip, entry, (Context *)context, &data, &frame, nullptr);
        ++count;
    }
    return count;
}
static NOINLINE int deeper(int n) { volatile int v = n; int got = n ? deeper(n - 1) : walk(); return got + (v - n); }

extern "C" void start()
{
    test_cpp();
    test_try();
    test_packed();
    say("a landing place hears what it catches", told_try(throw_nothing) == -1 && told_try(throw_number) == 1007);
    say("a C++ exception past __finally", throw_through_try(1) == 0xe0 && was("xfXF"));
    say("setjmp and longjmp", jump_plain() == 34 && was("jjj"));
    say("longjmp past __finally", jump_far() == 1 && was("jF"));
    int here = deeper(0);
    say("walking the stack", here >= 3 && deeper(5) == here + 5);
    void *places[20] = {};
    say("a list of return addresses", RtlCaptureStackBackTrace(0, 20, places, nullptr) >= 1 && places[0]);
    ExitProcess(failures);
}
