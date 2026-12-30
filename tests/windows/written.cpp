// Code that a program writes while it runs: thunks as Delphi, C++Builder, ATL and GCC make them for window procedures and nested
// functions, and small functions of its own. None of it can be converted before, so it runs step by step.
#include "report.h"

typedef unsigned char u8;
typedef unsigned short u16;
API u8 *__stdcall VirtualAlloc(void *, u32, u32, u32);
struct WindowClass { u32 style; void *procedure; int extra, more; HANDLE program, icon, cursor, brush; const char *menu, *name; };
API u16 __stdcall RegisterClassA(const WindowClass *);
API HANDLE __stdcall CreateWindowExA(u32, const char *, const char *, u32, int, int, int, int, HANDLE, HANDLE, HANDLE, void *);
API u32 __stdcall SendMessageA(HANDLE, u32, u32, u32);
API int __stdcall SetWindowLongA(HANDLE, int, int);
API u32 __stdcall CallWindowProcA(void *, HANDLE, u32, u32, u32);
API u32 __stdcall DefWindowProcA(HANDLE, u32, u32, u32);
API int __stdcall DestroyWindow(HANDLE);
struct Pointers { Record *record; void *context; };
enum : u32 { COMMIT = 0x3000, READ_WRITE = 4, RUN_READ_WRITE = 0x40 };
#define NOINLINE __declspec(noinline)

// Puts bytes one after the other.
struct Writer {
    u8 *at;
    Writer &operator()(u8 b) { *at++ = b; return *this; }
    template <typename... Rest> Writer &operator()(u8 b, Rest... rest) { *at++ = b; return (*this)(static_cast<u8>(rest)...); }
    Writer &number(u32 v) { *(u32 *)at = v, at += 4; return *this; }
    Writer &pointer(const void *p) { return number((u32)p); }
    Writer &far(u8 op, const void *to) { *at++ = op; return number((u32)to - (u32)at - 4); } // call or jmp
};
static u8 *memory;
static u8 *room(u32 bytes) { u8 *p = memory; memory += bytes + 15 & ~15u; return p; }

// -- Window procedures --------------------------------------------------------------------

struct Window { u32 seen, sum; };
static u32 __stdcall handle(Window *self, HANDLE window, u32 message, u32 w, u32 l)
{
    if (message < 0x400) return DefWindowProcA(window, message, w, l);
    ++self->seen, self->sum += w * 100 + l;
    if (message == 0x401) return SendMessageA(window, 0x400, w + 1, l) + 1; // from a thunk into Windows and into the thunk again
    return self->sum;
}
// Where Delphi's blocks end: ecx points to what follows the call, a function and its object.
static __declspec(naked) void common()
{
    __asm {
        push ebp
        mov ebp, esp
        push dword ptr [ebp + 20]
        push dword ptr [ebp + 16]
        push dword ptr [ebp + 12]
        push dword ptr [ebp + 8]
        push dword ptr [ecx + 4]
        call dword ptr [ecx]
        pop ebp
        ret 16
    }
}
// MakeObjectInstance: a block begins with pop ecx; jmp common. Each entry is a call of that, then the method.
static void *object_instance(u8 *block, int i, void *method, void *object)
{
    if (!block[0]) Writer{block}(0x59).far(0xe9, (void *)common);
    u8 *entry = block + 8 + i * 13;
    Writer{entry}.far(0xe8, block).pointer(method).pointer(object);
    return entry;
}
static void windows()
{
    static Window one, two;
    u8 *block = room(256);
    void *first = object_instance(block, 0, (void *)handle, &one), *second = object_instance(block, 1, (void *)handle, &two);
    WindowClass kind = {0, first, 0, 0, nullptr, nullptr, nullptr, nullptr, nullptr, "written"};
    say("a class with a thunk for its procedure", RegisterClassA(&kind) != 0);
    HANDLE window = CreateWindowExA(0, "written", "written", 0, 0, 0, 64, 64, nullptr, nullptr, nullptr, nullptr);
    say("its window is made", window != nullptr);
    say("a message goes through the thunk", SendMessageA(window, 0x400, 2, 3) == 203 && one.seen == 1);
    say("and one that sends another", SendMessageA(window, 0x401, 1, 0) == 203 + 100 + 200 + 1 && one.seen == 3);
    void *before = (void *)SetWindowLongA(window, -4, (int)second);
    say("Windows tells the thunk's address", before == first);
    say("another entry of the block has its own object", SendMessageA(window, 0x400, 1, 1) == 101 && one.seen == 3 && two.seen == 1);
    say("CallWindowProc takes a thunk", CallWindowProcA(before, window, 0x400, 0, 1) == 504 && one.seen == 4);
    DestroyWindow(window);
}

// -- ATL's and GCC's ----------------------------------------------------------------------

static u32 __stdcall with_this(Window *self, u32 message, u32 w, u32 l) { return self->sum + message + w * l; }
static u32 __fastcall by_register(Window *self) { return ++self->seen; }
static __declspec(naked) u32 nested() // GCC passes the frame of the function around it in ecx
{
    __asm {
        mov eax, [ecx]
        add eax, [esp + 4]
        ret
    }
}
static void thunks()
{
    Window self = {5, 1000};
    u8 *at = room(16);
    Writer{at}(0xc7, 0x44, 0x24, 4).pointer(&self).far(0xe9, (void *)with_this); // mov dword ptr [esp + 4], this; jmp
    auto window = (u32(__stdcall *)(u32, u32, u32, u32))at;
    say("ATL's thunk with the object on the stack", window(77, 1, 2, 3) == 1007);
    at = room(16);
    Writer{at}(0xb9).pointer(&self).far(0xe9, (void *)by_register); // mov ecx, this; jmp
    auto member = (u32(*)())at;
    say("ATL's thunk with the object in ecx", member() == 6 && member() == 7);
    at = room(16);
    Writer{at}(0xb9).pointer(&self).far(0xe9, (void *)nested);
    say("GCC's trampoline", ((u32(*)(u32))at)(4) == 11);
    at = (u8 *)VirtualAlloc(nullptr, 0x1000, COMMIT, READ_WRITE);
    Writer{at}(0xb9).pointer(&self).far(0xe9, (void *)nested);
    say("in memory that is not marked as code", ((u32(*)(u32))at)(5) == 12);
    u8 local[16];
    Writer{local}(0xb9).pointer(&self).far(0xe9, (void *)nested);
    say("on the stack", ((u32(*)(u32))(void *)local)(6) == 13);
}

// -- Functions ----------------------------------------------------------------------------

typedef u32(__cdecl *Function)(u32);
static u32 __cdecl twice(u32 v) { return v * 2; }
static void functions()
{
    u8 *at = room(16);
    Writer{at}(0xb8).number(41)(0xc3); // mov eax, 41; ret
    const Function fixed = (Function)at;
    bool good = fixed(0) == 41;
    for (u32 i = 0; i < 100; ++i) { // changed after it ran, with no word to Windows
        *(u32 *)(at + 1) = i * 3;
        good &= fixed(0) == i * 3;
    }
    say("it sees each change", good);

    at = room(32); // mov ecx, [esp + 4]; xor eax, eax; again: add eax, ecx; dec ecx; jnz again; ret
    Writer{at}(0x8b, 0x4c, 0x24, 4, 0x31, 0xc0, 0x01, 0xc8, 0x49, 0x75, 0xfb, 0xc3);
    say("a loop", ((Function)at)(1000) == 500500);

    at = room(48); // push ebx; mov ebx, [esp + 8]; push ebx; call twice; add esp, 4; add eax, ebx; call inner; pop ebx; ret; inner: neg eax; ret
    Writer w{at};
    w(0x53, 0x8b, 0x5c, 0x24, 8, 0x53).far(0xe8, (void *)twice)(0x83, 0xc4, 4, 0x01, 0xd8, 0xe8, 2, 0, 0, 0, 0x5b, 0xc3, 0xf7, 0xd8, 0xc3);
    say("it calls converted code and its own", ((Function)at)(7) == (u32)-21);

    at = room(16); // push offset twice; ret: a jump
    Writer{at}(0x68).pointer((void *)twice)(0xc3);
    say("a jump by push and ret", ((Function)at)(21) == 42);

    at = room(32); // call [esp + 4]; add eax, 1; ret
    Writer{at}(0xff, 0x54, 0x24, 4, 0x83, 0xc0, 1, 0xc3);
    say("GetCurrentThreadId through it", ((Function)at)((u32)&GetCurrentThreadId) == GetCurrentThreadId() + 1);

    at = room(32); // writes the number in its own next instruction: mov byte ptr [next + 1], 9; next: mov eax, 5; ret
    Writer{at}(0xc6, 0x05).pointer(at + 8)(9, 0xb8).number(5)(0xc3);
    say("it changes itself", ((Function)at)(0) == 9);
}
static u32 __stdcall thread(void *f) { return ((Function)f)(100); }
static void threads()
{
    u8 *at = room(32);
    Writer{at}(0x8b, 0x4c, 0x24, 4, 0x31, 0xc0, 0x01, 0xc8, 0x49, 0x75, 0xfb, 0xc3);
    u8 *start = room(32); // push offset at; call thread; ret 4
    Writer{start}(0x68).pointer(at).far(0xe8, (void *)thread)(0xc2, 4, 0);
    HANDLE h = CreateThread(nullptr, 0, (u32(__stdcall *)(void *))start, nullptr, 0, nullptr);
    u32 code = 0;
    WaitForSingleObject(h, 5000), GetExitCodeThread(h, &code), CloseHandle(h);
    say("a thread begins in it", code == 5050);
}

// -- Faults -------------------------------------------------------------------------------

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
static u32 __cdecl raise(u32 v) { RaiseException(0xe0001234u, 0, 1, &v); return 1; }
static void faults()
{
    u8 *at = room(32); // mov ecx, [esp + 4]; xor eax, eax; mov eax, [ecx]; ret
    Writer{at}(0x8b, 0x4c, 0x24, 4, 0x31, 0xc0, 0x8b, 0x01, 0xc3);
    u32 value = 1234;
    say("it reads", guarded(at, (u32)&value) == 1234);
    say("a bad pointer in it is an exception", guarded(at, 0x10) == 0xc0000005u && seen.info[1] == 0x10);
    say("at the right place", seen.address == at + 6);
    say("and it goes on after that", guarded(at, (u32)&value) == 1234);
    u8 *divide = room(32); // mov ecx, [esp + 4]; mov eax, 100; cdq; idiv ecx; ret
    Writer{divide}(0x8b, 0x4c, 0x24, 4, 0xb8).number(100)(0x99, 0xf7, 0xf9, 0xc3);
    say("it divides", guarded(divide, 7) == 14);
    say("a division by zero is an exception", guarded(divide, 0) == 0xc0000094u && seen.address == divide + 10);
    u8 *through = room(32); // push [esp + 4]; call raise; add esp, 4; ret
    Writer{through}(0xff, 0x74, 0x24, 4).far(0xe8, (void *)raise)(0x83, 0xc4, 4, 0xc3);
    say("an exception goes through it", guarded(through, 5) == 0xe0001234u && seen.info[0] == 5);
    bool good = true;
    for (int i = 0; i < 2000; ++i) good &= guarded(at, 0x10) == 0xc0000005u && guarded(through, 5) == 0xe0001234u;
    say("many times", good);
}

// Jumps out of it while the stack pointer is not what it was when it began.
static u32 kept_stack;
static __declspec(naked) void stack_back() { __asm { mov esp, kept_stack
                                                     add eax, 37
                                                     ret } }
static __declspec(naked) u32 __cdecl room_from(void *) // how much lower the stack is after a call of written code
{
    __asm {
        push ebp
        mov ebp, esp
        mov eax, 64
        call dword ptr [ebp + 8]
        mov eax, ebp
        sub eax, esp
        mov esp, ebp
        pop ebp
        ret
    }
}
static void stacks()
{
    u8 *number = room(32); // mov [kept_stack], esp; mov esp, 5; mov eax, esp; jmp stack_back
    Writer{number}(0x89, 0x25).pointer(&kept_stack)(0xbc).number(5)(0x89, 0xe0).far(0xe9, (void *)stack_back);
    say("esp as a plain number, and a jump out", ((u32(__cdecl *)())(void *)number)() == 42);
    u8 *lower = room(32); // mov ecx, esp; add ecx, 4; sub ecx, eax; mov eax, [esp]; mov esp, ecx; jmp eax
    Writer{lower}(0x89, 0xe1, 0x83, 0xc1, 4, 0x29, 0xc1, 0x8b, 0x04, 0x24, 0x89, 0xcc, 0xff, 0xe0);
    say("a jump back that leaves the stack lower", room_from(lower) == 64);
}

extern "C" void start()
{
    memory = VirtualAlloc(nullptr, 0x10000, COMMIT, RUN_READ_WRITE);
    windows();
    thunks();
    functions();
    threads();
    faults();
    stacks();
    ExitProcess(failures);
}
