// __try, throw and catch, setjmp and types in a 32-bit program that leaves them to msvcrt.dll.
#include "report.h"

typedef int JumpBuffer[16];
API __attribute__((returns_twice)) int __cdecl _setjmp3(JumpBuffer, int, ...);
extern "C" __attribute__((returns_twice)) int __cdecl _setjmp(JumpBuffer); // through a jump that the linker makes
API __declspec(noreturn) void __cdecl longjmp(JumpBuffer, int);
extern "C" void __cdecl _EH_prolog();
API int __cdecl strcmp(const char *, const char *);
API void *__cdecl memmove(void *, const void *, u32);
API bool __cdecl __uncaught_exception();
extern "C" int _fltused = 0;
void operator delete(void *block, u32) noexcept { operator delete(block); }
#pragma function(memset, memcpy)
extern "C" void *memset(void *to, int value, u32 n) { for (u32 i = 0; i < n; ++i) ((volatile char *)to)[i] = (char)value; return to; }
extern "C" void *memcpy(void *to, const void *from, u32 n) { for (u32 i = 0; i < n; ++i) ((volatile char *)to)[i] = ((const char *)from)[i]; return to; }
extern "C" const void *type_info_table[1] __asm__("??_7type_info@@6B@") = {nullptr};

#define NOINLINE __attribute__((noinline))
#define IMPORTED __declspec(dllimport)
class IMPORTED exception {
public:
    exception(const char *const &), exception(const exception &), exception();
    exception &operator=(const exception &);
    virtual ~exception();
    virtual const char *what() const;
private:
    const char *text;
    int owned;
};
class IMPORTED bad_cast : public exception { public: bad_cast(const char *const &), bad_cast(const bad_cast &); virtual ~bad_cast(); };

static char order[64];
static int at;
static void note(char c) { order[at++] = c, order[at] = 0; }
static bool noted(const char *wanted)
{
    const bool right = !strcmp(order, wanted);
    if (!right) OutputDebugStringA(order), OutputDebugStringA(" was the order\n");
    return at = 0, order[0] = 0, right;
}
struct Guard { char name; ~Guard() { note(name); } };
struct Base { int base = 1; virtual ~Base() {} };
struct Other { int other = 2; virtual ~Other() {} };
struct Derived : Other, Base { int derived = 3; };
struct Counted {
    static int alive;
    int value;
    explicit Counted(int v) : value(v) { ++alive; }
    Counted(const Counted &from) : value(from.value) { ++alive; }
    ~Counted() { --alive; }
};
int Counted::alive;

static Derived *one_derived;
NOINLINE static void throw_kind(int kind)
{
    Guard g = {'g'};
    switch (kind) {
    case 0: throw 7;
    case 1: throw Counted(8);
    case 2: throw "text";
    case 3: throw one_derived;
    case 4: throw Derived();
    case 5: throw 2.5;
    }
}
NOINLINE static int catch_kind(int kind)
{
    Guard outer = {'o'};
    try {
        Guard inner = {'i'};
        throw_kind(kind);
    } catch (int v) { return v;
    } catch (Counted c) { return c.value * 10 + Counted::alive; // the thrown one and this copy
    } catch (const char *t) { return t[0];
    } catch (Base *b) { return 200 + b->base;
    } catch (const Base &b) { return 300 + b.base;
    } catch (...) { return -1; }
    return 0;
}
NOINLINE static int again()
{
    try {
        Guard g = {'1'};
        try {
            Guard h = {'2'};
            throw Counted(4);
        } catch (Counted &c) {
            c.value = 5;
            note('c');
            throw;
        }
    } catch (Counted &c) { return c.value * 10 + Counted::alive; }
    return 0;
}
NOINLINE static int out_of_catch() // another exception leaves the block, and the first one's object goes
{
    try {
        try { throw Counted(1); } catch (const Counted &) {
            Guard g = {'x'};
            throw 77;
        }
    } catch (int v) { return v + Counted::alive; }
    return 0;
}
NOINLINE static int again_inside() // the block that caught it still has it after an inner one took it too
{
    try { throw Counted(6); } catch (Counted &c) {
        try { throw; } catch (Counted &same) { same.value = 7; }
        return c.value * 10 + Counted::alive;
    }
    return 0;
}
NOINLINE static int inside_catch() // a try block in a catch block, and the function's own stack behind both
{
    volatile int sum = 1;
    try {
        try { throw 1; } catch (int a) {
            try { throw 10; } catch (int b) { sum += a + b; }
            sum *= 2;
            throw 100;
        }
    } catch (int c) { sum += c; }
    return sum;
}
NOINLINE static int go_on() // after a catch block the function has its own variables and stack
{
    int sum = 0;
    for (int i = 0; i < 50; ++i) {
        volatile int kept = i;
        try {
            if (i % 5 == 0) throw i;
            ++sum;
        } catch (int v) { sum += v == kept ? 100 : 100000; }
    }
    return sum;
}
struct Watcher { ~Watcher() { note(__uncaught_exception() ? 'u' : 'n'); } };

NOINLINE static int filter(u32 code, u32 wanted) { return note('f'), code == wanted; }
NOINLINE static void write_low() { *(volatile int *)16 = 1; } // the compiler expects a fault in a __try block only from calls
NOINLINE static void fail(int kind)
{
    __try {
        if (kind == 0) write_low();
        if (kind == 1) RaiseException(0x1234, 0, 0, nullptr);
    } __finally { note('e'); }
}
NOINLINE static int guarded(int kind)
{
    __try {
        __try { fail(kind); }
        __except (filter(_exception_code(), 0xc0000005)) { note('a'); return 1; }
    } __except (filter(_exception_code(), 0x1234)) { note('b'); return 2; }
    return 3;
}
NOINLINE static int carry_on()
{
    int answer = 0;
    __try { RaiseException(0x77, 0, 0, nullptr); answer = 5; }
    __except (note('f'), -1) { answer = 6; }
    return answer;
}
NOINLINE static int catch_number() { try { fail(0); } catch (int) { return 1; } return 0; }
NOINLINE static int fault_goes_by()
{
    __try { return catch_number(); }
    __except (1) { return 2; }
}

static JumpBuffer place;
NOINLINE static void jump(int value) { longjmp(place, value); }
NOINLINE static void jump_over_finally(int value)
{
    __try { jump(value); }
    __finally { note('l'); }
}
NOINLINE static int jumps_by_pointer(int value)
{
    volatile int before = 5;
    const int came = _setjmp3(place, 0);
    if (!came) jump(value);
    return came * 10 + before;
}
NOINLINE static int jumps_by_name(int value)
{
    volatile int before = 6;
    const int came = _setjmp(place);
    if (!came) jump_over_finally(value);
    return came * 10 + before;
}

extern "C" __declspec(naked) int __cdecl frame_by_library()
{
    __asm {
        mov eax, 0x12345
        call _EH_prolog
        xor eax, eax
        lea ecx, [ebp - 12]
        cmp ecx, fs:[0]
        jne over
        cmp ecx, esp
        jne over
        cmp dword ptr [ebp - 4], -1
        jne over
        mov ecx, [ebp - 8]
        cmp ecx, 0x12345
        jne over
        mov eax, 1
    over:
        mov ecx, [ebp - 12]
        mov fs:[0], ecx
        leave
        ret
    }
}

struct Swimmer { virtual void swim() {} int depth = 3; };
struct Whale : virtual Base, virtual Swimmer { int size = 9; };
struct Duck : Base, Swimmer { int feathers = 100; };
NOINLINE static void classes()
{
    Duck duck;
    Whale whale;
    Base *volatile base = &duck, *volatile large = &whale;
    say("dynamic_cast", dynamic_cast<Duck *>((Base *)base) == &duck && dynamic_cast<Swimmer *>((Base *)base) == &duck && !dynamic_cast<Whale *>((Base *)base));
    say("with virtual bases", dynamic_cast<Swimmer *>((Base *)large) == &whale && dynamic_cast<Whale *>((Base *)large) == &whale && dynamic_cast<void *>((Base *)large) == &whale);
    int caught = 0;
    try { caught = dynamic_cast<Whale &>(*(Base *)base).size; } catch (const bad_cast &e) { caught = 1000 + (e.what()[0] == 'B'); }
    say("bad_cast", caught == 1001);
    try { caught = dynamic_cast<Whale &>(*(Base *)base).size; } catch (const exception &) { caught = 5; }
    say("as an exception", caught == 5);
    const char *text = "own text";
    exception first(text), second(first), third;
    third = second;
    say("the library's class exception", !strcmp(third.what(), "own text") && third.what() != text && !strcmp(exception().what(), "Unknown exception"));
}

extern "C" void start()
{
    Derived derived;
    one_derived = &derived;
    say("a number", catch_kind(0) == 7 && noted("gio"));
    say("an object, which is copied and destroyed", catch_kind(1) == 82 && noted("gio") && !Counted::alive);
    say("a text", catch_kind(2) == 't' && noted("gio"));
    say("a pointer to a class as one to its second base", catch_kind(3) == 201 && noted("gio"));
    say("an object by its second base", catch_kind(4) == 301 && noted("gio"));
    say("catch (...)", catch_kind(5) == -1 && noted("gio"));
    say("none", catch_kind(6) == 0 && noted("gio"));
    say("throw again", again() == 51 && noted("2c1") && !Counted::alive);
    say("throw something else in a catch block", out_of_catch() == 77 && noted("x") && !Counted::alive);
    say("throw again inside the block", again_inside() == 71 && !Counted::alive);
    say("a try block in a catch block", inside_catch() == 124);
    say("many, one after another", go_on() == 1040);
    try { Watcher w; throw 1; } catch (int) { Watcher w; }
    say("__uncaught_exception", noted("un"));
    say("__except takes what its filter wants", guarded(0) == 1 && noted("fea"));
    say("and the outer one the rest", guarded(1) == 2 && noted("ffeb"));
    say("nothing raised", guarded(2) == 3 && noted("e"));
    say("a filter that carries on", carry_on() == 5 && noted("f"));
    say("catch (int) lets a fault pass", fault_goes_by() == 2 && noted("e"));
    say("longjmp", jumps_by_pointer(3) == 35 && jumps_by_pointer(0) == 15);
    say("longjmp runs __finally", jumps_by_name(4) == 46 && noted("l"));
    say("_EH_prolog", frame_by_library() == 1);
    classes();
    ExitProcess(failures);
}
