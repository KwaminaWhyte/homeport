// A 32-bit Windows program that takes all the memory it can get, as large games come near to doing: 2 GB of addresses, and 4 GB when
// its header says that it can use them. It is built both ways. What lies at the far end has to work like any other memory.
#include "report.h"

API char *__stdcall VirtualAlloc(void *, u32, u32, u32);
API int __stdcall VirtualFree(void *, u32, u32);
struct Information { char *base, *block; u32 block_protect, size, state, protect, type; };
API u32 __stdcall VirtualQuery(const void *, Information *, u32);
struct Status { u32 length, load, physical, free_physical, file, free_file, space, free_space; };
API void __stdcall GlobalMemoryStatus(Status *);
struct System { u32 kind, page; char *first, *last; u32 mask, count, type, grain, model; };
API void __stdcall GetSystemInfo(System *);
API HANDLE __stdcall GetModuleHandleA(const char *);
API HANDLE __stdcall GetProcessHeap();
API char *__stdcall HeapAlloc(HANDLE, u32, u32);
API int __stdcall HeapFree(HANDLE, u32, void *);
API HANDLE __stdcall CreateFileA(const char *, u32, u32, void *, u32, u32, HANDLE);
API int __stdcall ReadFile(HANDLE, void *, u32, u32 *, void *);
API int __stdcall WriteFile(HANDLE, const void *, u32, u32 *, void *);
API int __stdcall DeleteFileA(const char *);
struct Class { u32 style; int(__stdcall *procedure)(HANDLE, u32, u32, int); int extra, more; HANDLE program, icon, cursor, brush; const char *menu, *name; };
API unsigned short __stdcall RegisterClassA(const Class *);
API HANDLE __stdcall CreateWindowExA(u32, const char *, const char *, u32, int, int, int, int, HANDLE, HANDLE, HANDLE, void *);
API int __stdcall DefWindowProcA(HANDLE, u32, u32, int);
API int __stdcall SendMessageA(HANDLE, u32, u32, int);
API int __stdcall GetWindowTextA(HANDLE, char *, int);
API int __stdcall DestroyWindow(HANDLE);

enum : u32 { COMMIT = 0x1000, RESERVE = 0x2000, RELEASE = 0x8000, FREE = 0x10000, READ_WRITE = 4, RUN_READ_WRITE = 0x40, MB = 1 << 20, BLOCK = 16 * MB, MOST = 256,
             ACCESS = 0xc0000005, UPPER = 0x80000000, GIVE = 0x401, SET_TEXT = 12 };
#define NOINLINE __declspec(noinline)

static char *taken[MOST], *small_ones[2 * MOST];
static bool large; // what this program's own header says
static u32 told_address;
struct Pointers { Record *record; void *context; };
static int keep(Pointers *p) { told_address = p->record->info[1]; return 1; }
NOINLINE static void poke(volatile char *p, char value) { *p = value; }
NOINLINE static u32 try_write(char *p)
{
    __try {
        poke(p, 1);
    } __except (keep((Pointers *)_exception_info())) {
        return 1;
    }
    return 0;
}

static u32 take_all()
{
    u32 count = 0;
    while (count < MOST && (taken[count] = VirtualAlloc(nullptr, BLOCK, RESERVE | COMMIT, READ_WRITE))) {
        *(u32 *)taken[count] = count + 1;
        *(u32 *)(taken[count] + BLOCK - 4) = count + 1;
        ++count;
    }
    return count;
}
static bool all_kept(u32 count)
{
    for (u32 i = 0; i < count; ++i) if (*(u32 *)taken[i] != i + 1 || *(u32 *)(taken[i] + BLOCK - 4) != i + 1) return false;
    return true;
}
static u32 highest(u32 count)
{
    u32 best = 0;
    for (u32 i = 1; i < count; ++i) if (taken[i] > taken[best]) best = i;
    return best;
}
// What is left is too small for a block: taken too, in pieces of 1 MB and then of 64 KB.
static u32 take_rest()
{
    u32 count = 0;
    for (u32 size = MB; size >= 0x10000; size /= 16) {
        while (count < 2 * MOST && (small_ones[count] = VirtualAlloc(nullptr, size, RESERVE, READ_WRITE))) ++count;
    }
    return count;
}
static bool give_all(u32 count, u32 rest)
{
    bool good = true;
    for (u32 i = 0; i < rest; ++i) good &= VirtualFree(small_ones[i], 0, RELEASE) != 0;
    for (u32 i = 0; i < count; ++i) good &= VirtualFree(taken[i], 0, RELEASE) != 0;
    return good;
}

static char *given;
static int __stdcall procedure(HANDLE window, u32 message, u32 w, int l)
{
    if (message != GIVE) return DefWindowProcA(window, message, w, l);
    given = (char *)l;
    return l; // an address as an answer
}
static u32 __stdcall on_a_far_stack(void *where)
{
    volatile char here = 1;
    *(u32 *)where = (u32)&here;
    return 7;
}

// The block at the far end is free now, and nothing else is: whatever is asked for lies there.
static void far_end()
{
    const u32 from = large ? UPPER : 0;
    HANDLE heap = GetProcessHeap();
    char *texture = HeapAlloc(heap, 0, 15 * MB);
    say("the heap finds the last room", texture && (u32)texture >= from);
    poke(texture, 1), poke(texture + 15 * MB - 1, 1);
    say("and gives it back", HeapFree(heap, 0, texture));

    char *p = VirtualAlloc(nullptr, MB, COMMIT, READ_WRITE);
    Information i = {};
    say("a small block there", p && (u32)p >= from && VirtualQuery(p + 0x1000, &i, sizeof i) == sizeof i && i.block == p && i.size == MB - 0x1000 && i.state == COMMIT);
    const char text[] = "far away";
    memcpy(p, text, sizeof text);
    u32 done = 0;
    HANDLE file = CreateFileA("all_memory.tmp", 0xc0000000, 0, nullptr, 2, 0, nullptr);
    say("a file is written from it", WriteFile(file, p, sizeof text, &done, nullptr) && done == sizeof text);
    CloseHandle(file);
    file = CreateFileA("all_memory.tmp", 0x80000000, 0, nullptr, 3, 0, nullptr);
    say("and read to it", ReadFile(file, p + 0x8000, 100, &done, nullptr) && done == sizeof text && p[0x8000] == 'f' && p[0x8007] == 'y');
    CloseHandle(file);
    DeleteFileA("all_memory.tmp");

    Class c = {0, procedure, 0, 0, GetModuleHandleA(nullptr), nullptr, nullptr, nullptr, nullptr, "far"};
    RegisterClassA(&c);
    HANDLE window = CreateWindowExA(0, "far", "near", 0, 0, 0, 100, 100, nullptr, nullptr, c.program, nullptr);
    say("a message carries its address, and the answer too", window && (char *)SendMessageA(window, GIVE, 0, (int)p) == p && given == p);
    SendMessageA(window, SET_TEXT, 0, (int)p);
    char title[16] = {};
    say("a title is read from it", GetWindowTextA(window, title, sizeof title) == 8 && title[0] == 'f' && title[7] == 'y');
    say("and written to it", GetWindowTextA(window, p + 0x100, 16) == 8 && p[0x100] == 'f' && !p[0x108]);
    DestroyWindow(window);
    VirtualFree(p, 0, RELEASE);

    p = VirtualAlloc(nullptr, MB, COMMIT, RUN_READ_WRITE);
    const unsigned char answer_42[] = {0xb8, 42, 0, 0, 0, 0xc3};
    memcpy(p, answer_42, sizeof answer_42);
    say("code that is written there runs", p && ((int(__cdecl *)())p)() == 42);
    VirtualFree(p, 0, RELEASE);
    p = VirtualAlloc(nullptr, MB, RESERVE, READ_WRITE);
    say("a fault there is told", p && try_write(p + 0x4321) && told_address == (u32)p + 0x4321);
    VirtualFree(p, 0, RELEASE);
}

// Comes last: the stack of a thread that ended is kept for the next one.
static void far_thread()
{
    u32 stack = 0, code = 0;
    HANDLE thread = CreateThread(nullptr, 0, on_a_far_stack, &stack, 0, nullptr);
    WaitForSingleObject(thread, FOREVER);
    GetExitCodeThread(thread, &code);
    say("a thread has its stack there", code == 7 && stack >= (large ? (u32)UPPER : 0));
    CloseHandle(thread);
}

extern "C" void __stdcall start()
{
    const char *own = (const char *)GetModuleHandleA(nullptr);
    large = *(const unsigned short *)(own + *(const u32 *)(own + 0x3c) + 22) & 0x20;
    const u32 end = large ? 0xffff0000 : 0x7fff0000;
    Status before = {}, after = {};
    GlobalMemoryStatus(&before);
    System system = {};
    GetSystemInfo(&system);
    say("how many addresses there are", before.space == end - 0x10000 && system.first == (char *)0x10000 && system.last == (char *)end - 1);
    Information i = {};
    say("none are past the end", VirtualQuery((char *)end - 0x1000, &i, sizeof i) && !VirtualQuery((char *)end, &i, sizeof i)
        && !VirtualAlloc((char *)end, 0x10000, RESERVE, READ_WRITE));
    say("more than all there is", !VirtualAlloc(nullptr, 0xfffff000, RESERVE, READ_WRITE) && !VirtualAlloc(nullptr, 0xffffffff, RESERVE, READ_WRITE)
        && !HeapAlloc(GetProcessHeap(), 0, 0xfffffff0));

    u32 count = take_all(), rest = take_rest(), far = highest(count);
    say_number("blocks of 16 MB: ", count);
    say_number("smaller ones: ", rest);
    say("then there is no room at all", rest < 2 * MOST && !VirtualAlloc(nullptr, 1, RESERVE, READ_WRITE) && GetLastError() == 8);
    say("most of it can be had", count * 16 >= (large ? 3300u : 1400u));
    say("nothing above 2 GB unless the program may", ((u32)taken[far] >= UPPER) == large);
    say("no block lies in another", all_kept(count));
    VirtualFree(taken[far], 0, RELEASE);
    char *const last = taken[far];
    far_end();
    say("the last one again, at its place", (taken[far] = VirtualAlloc(last, BLOCK, RESERVE | COMMIT, READ_WRITE)) == last && !*(u32 *)last && !*(u32 *)(last + BLOCK - 4));
    *(u32 *)last = *(u32 *)(last + BLOCK - 4) = far + 1;
    say("the others are as they were", all_kept(count));
    say("all of it goes back", give_all(count, rest));
    GlobalMemoryStatus(&after);
    say("and is free again", before.free_space - after.free_space < 2 * MB);
    say("and can be had again", take_all() == count && take_rest() == rest && all_kept(count));
    VirtualFree(taken[highest(count)], 0, RELEASE);
    far_thread();
    ExitProcess(failures);
}
