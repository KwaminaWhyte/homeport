// Code that a 64-bit program writes while it runs: thunks as ATL and GCC make them, and small functions of its own. None of it
// can be converted before, so it runs step by step. tests/windows/written.cpp is the same for 32-bit programs.
#include "report.h"

struct Record { u32 code, flags; Record *next; void *address; u32 count; u64 info[15]; };
struct Pointers { Record *record; void *context; };
struct WindowClass { u32 style; void *procedure; int extra, more; HANDLE instance, icon, cursor, brush; const char *menu, *name; };
API u16 RegisterClassA(const WindowClass *);
API HANDLE CreateWindowExA(u32, const char *, const char *, u32, int, int, int, int, HANDLE, HANDLE, HANDLE, void *);
API u64 DefWindowProcA(HANDLE, u32, u64, u64);
API u64 SendMessageA(HANDLE, u32, u64, u64);
API u64 SetWindowLongPtrA(HANDLE, int, u64);
API u64 CallWindowProcA(void *, HANDLE, u32, u64, u64);
API int DestroyWindow(HANDLE);
API u8 *VirtualAlloc(void *, u64, u32, u32);
API void RaiseException(u32, u32, u32, const u64 *);
API HANDLE CreateThread(void *, u64, void *, void *, u32, u32 *);
API u32 WaitForSingleObject(HANDLE, u32);
API u32 GetCurrentThreadId();
extern "C" void *_exception_info();
enum : u32 { COMMIT = 0x3000, READ_WRITE = 4, RUN_READ_WRITE = 0x40 };

// Puts bytes one after the other.
struct Writer {
    u8 *at;
    Writer &operator()(u8 b) { *at++ = b; return *this; }
    template <typename... Rest> Writer &operator()(u8 b, Rest... rest) { *at++ = b; return (*this)(static_cast<u8>(rest)...); }
    Writer &number(u32 v) { memcpy(at, &v, 4), at += 4; return *this; }
    Writer &pointer(const void *p) { memcpy(at, &p, 8), at += 8; return *this; }
};
static u8 *memory;
static u8 *room(u32 bytes) { u8 *p = memory; memory += bytes + 15 & ~15u; return p; }
typedef u64 (*Function)(u64);

struct Window { u64 seen, sum; };
static u64 handle(Window *self, u32 message, u64 w, u64 l) // the thunk has put its object where the window was
{
    if (message < 0x400) return message == 0x81; // WM_NCCREATE
    return ++self->seen, self->sum += w * 100 + l;
}
static u8 *thunk(void *object, void *function) // mov rcx, object; mov rax, function; jmp rax
{
    u8 *at = room(32);
    Writer{at}(0x48, 0xb9).pointer(object)(0x48, 0xb8).pointer(function)(0xff, 0xe0);
    return at;
}
static void windows()
{
    static Window one, two;
    u8 *first = thunk(&one, (void *)handle), *second = thunk(&two, (void *)handle);
    WindowClass kind = {0, first, 0, 0, GetModuleHandleA(nullptr), nullptr, nullptr, nullptr, nullptr, "written"};
    say("a class with a thunk for its procedure", RegisterClassA(&kind) != 0);
    HANDLE window = CreateWindowExA(0, "written", "written", 0, 0, 0, 64, 64, nullptr, nullptr, kind.instance, nullptr);
    say("its window is made", window != nullptr);
    say("a message goes through the thunk", SendMessageA(window, 0x400, 2, 3) == 203 && one.seen == 1);
    say("Windows tells the thunk's address", SetWindowLongPtrA(window, -4, (u64)second) == (u64)first);
    say("another thunk has its own object", SendMessageA(window, 0x400, 1, 1) == 101 && one.seen == 1 && two.seen == 1);
    say("CallWindowProc takes a thunk", CallWindowProcA(first, window, 0x400, 0, 1) == 204 && one.seen == 2);
    DestroyWindow(window);
}

static NOINLINE u64 twice(u64 v) { return v * 2; }
static u64 (*volatile twice_)(u64) = twice;
extern "C" u64 nested(u64); // GCC passes the frame of the function around it in r10
__asm__(".text\n.globl nested\nnested:\n mov rax, [r10]\n add rax, rcx\n ret\n");
static void functions()
{
    u64 frame = 1000;
    u8 *at = room(32); // mov r11, nested; mov r10, frame; rex.WB jmp r11
    Writer{at}(0x49, 0xbb).pointer((void *)nested)(0x49, 0xba).pointer(&frame)(0x49, 0xff, 0xe3);
    say("GCC's trampoline", ((Function)at)(7) == 1007);
    at = VirtualAlloc(nullptr, 0x1000, COMMIT, READ_WRITE);
    Writer{at}(0x49, 0xbb).pointer((void *)nested)(0x49, 0xba).pointer(&frame)(0x49, 0xff, 0xe3);
    say("in memory that is not marked as code", ((Function)at)(8) == 1008);

    at = room(16);
    Writer{at}(0xb8).number(41)(0xc3); // mov eax, 41; ret
    bool good = ((Function)at)(0) == 41;
    for (u32 i = 0; i < 100; ++i) memcpy(at + 1, &i, 4), good &= ((Function)at)(0) == i;
    say("it sees each change", good);

    at = room(32); // xor eax, eax; again: add rax, rcx; dec rcx; jnz again; ret
    Writer{at}(0x31, 0xc0, 0x48, 0x01, 0xc8, 0x48, 0xff, 0xc9, 0x75, 0xf8, 0xc3);
    say("a loop", ((Function)at)(100000) == 5000050000ull);

    at = room(48); // push rbx; sub rsp, 32; mov rbx, rcx; mov rax, twice; call rax; add rax, rbx; add rsp, 32; pop rbx; ret
    Writer{at}(0x53, 0x48, 0x83, 0xec, 32, 0x48, 0x89, 0xcb, 0x48, 0xb8).pointer((void *)twice_)(0xff, 0xd0, 0x48, 0x01, 0xd8, 0x48, 0x83, 0xc4, 32, 0x5b, 0xc3);
    say("it calls converted code", ((Function)at)(7) == 21);

    at = room(48); // sub rsp, 40; call [rip + to]; inc rax; add rsp, 40; ret; to: GetCurrentThreadId
    Writer{at}(0x48, 0x83, 0xec, 40, 0xff, 0x15).number(8)(0x48, 0xff, 0xc0, 0x48, 0x83, 0xc4, 40, 0xc3).pointer((void *)&GetCurrentThreadId);
    say("it calls Windows", ((Function)at)(0) == GetCurrentThreadId() + 1ull);
}
static u64 total;
static u32 thread(void *place) { total = ((Function)place)(100); return 0; }
static void threads()
{
    u8 *at = room(32);
    Writer{at}(0x31, 0xc0, 0x48, 0x01, 0xc8, 0x48, 0xff, 0xc9, 0x75, 0xf8, 0xc3);
    HANDLE h = CreateThread(nullptr, 0, thunk(at, (void *)thread), nullptr, 0, nullptr);
    say("a thread begins in it", WaitForSingleObject(h, 5000) == 0 && total == 5050);
    CloseHandle(h);
}

static Record seen;
static int keep(Pointers *p) { seen = *p->record; return 1; }
static NOINLINE u64 guarded(void *code, u64 v)
{
    __try {
        return ((Function)code)(v);
    } __except (keep((Pointers *)_exception_info())) {
        return seen.code;
    }
}
static u64 raise(u64 v) { RaiseException(0xe0001234u, 0, 1, &v); return 1; }
static void faults()
{
    u8 *at = room(16); // xor eax, eax; mov rax, [rcx]; ret
    Writer{at}(0x31, 0xc0, 0x48, 0x8b, 0x01, 0xc3);
    u64 value = 1234;
    say("it reads", guarded(at, (u64)&value) == 1234);
    say("a bad pointer in it is an exception", guarded(at, 0x10) == 0xc0000005u && seen.info[1] == 0x10);
    say("at the right place", seen.address == at + 2);
    u8 *divide = room(16); // mov eax, 100; cdq; idiv ecx; ret
    Writer{divide}(0xb8).number(100)(0x99, 0xf7, 0xf9, 0xc3);
    say("it divides", guarded(divide, 7) == 14);
    say("a division by zero is an exception", guarded(divide, 0) == 0xc0000094u && seen.address == divide + 6);
    u8 *through = room(16); // mov rax, raise; jmp rax
    Writer{through}(0x48, 0xb8).pointer((void *)raise)(0xff, 0xe0);
    say("an exception goes through it", guarded(through, 5) == 0xe0001234u && seen.info[0] == 5);
    bool good = true;
    for (int i = 0; i < 2000; ++i) good &= guarded(at, 0x10) == 0xc0000005u && guarded(through, 5) == 0xe0001234u;
    say("many times", good);
}

extern "C" void start()
{
    memory = VirtualAlloc(nullptr, 0x10000, COMMIT, RUN_READ_WRITE);
    windows();
    functions();
    threads();
    faults();
    ExitProcess(failures);
}
