// OpenMP for 32-bit programs of Visual C++ 2008: what their compiler calls for "#pragma omp", and the functions of omp.h.
// A team has one worker, which OpenMP leaves to the library to decide. Threads of a 32-bit program take turns on one Mac thread (convert/runtime/
// threads.cpp), so more workers would do the same sums and lose time in changing places. Loops, barriers and "single" are then plain code.
// The functions of omp.h follow OpenMP 2.0. What the compiler's own calls are given was read in an open source program, GraphicsMagick 1.3.36.
#define OMP(type) extern "C" __declspec(dllexport) type __cdecl
#define WINDOWS(type) extern "C" __declspec(dllimport) type __stdcall
struct Section { void *debug; long count, depth; void *owner, *waiting; unsigned long spins; };
WINDOWS(void) InitializeCriticalSection(Section *);
WINDOWS(void) DeleteCriticalSection(Section *);
WINDOWS(void) EnterCriticalSection(Section *);
WINDOWS(int) TryEnterCriticalSection(Section *);
WINDOWS(void) LeaveCriticalSection(Section *);
WINDOWS(void *) GetProcessHeap();
WINDOWS(void *) HeapAlloc(void *, unsigned long, unsigned);
WINDOWS(int) HeapFree(void *, unsigned long, void *);
WINDOWS(unsigned long) TlsAlloc();
WINDOWS(int) TlsFree(unsigned long);
WINDOWS(void *) TlsGetValue(unsigned long);
WINDOWS(int) TlsSetValue(unsigned long, void *);
WINDOWS(int) QueryPerformanceCounter(long long *);
WINDOWS(int) QueryPerformanceFrequency(long long *);
extern "C" void *_InterlockedCompareExchangePointer(void *volatile *, void *, void *);
extern "C" long _InterlockedExchangeAdd(long volatile *, long);
#pragma intrinsic(_InterlockedCompareExchangePointer, _InterlockedExchangeAdd)
extern "C" int _fltused = 0;

// -- Where each thread is --------------------------------------------------------------------------------------------------------------------
// A loop whose pieces are handed out is remembered by the region it is in: its body may begin a region with a loop of its own.
struct Region { int first, last, waiting, kept; }; // kept: in the heap, and not in the stack of _vcomp_fork
static unsigned long slot;
static Region *region()
{
    auto *here = static_cast<Region *>(TlsGetValue(slot));
    if (!here) { // outside of any region
        here = static_cast<Region *>(HeapAlloc(GetProcessHeap(), 8 /* zeroed */, sizeof(Region)));
        here->kept = 1, TlsSetValue(slot, here);
    }
    return here;
}
extern "C" int __stdcall start_dll(void *, unsigned long why, void *)
{
    if (why == 1) return (slot = TlsAlloc()) != 0xffffffff;
    auto *const mine = why == 0 || why == 3 ? static_cast<Region *>(TlsGetValue(slot)) : nullptr;
    if (mine && mine->kept) HeapFree(GetProcessHeap(), 0, mine), TlsSetValue(slot, nullptr);
    if (why == 0) TlsFree(slot);
    return 1;
}

// -- What the compiler calls -----------------------------------------------------------------------------------------------------------------
// The body of a region is a function that gets the `count` arguments behind it. The first argument is the region's if(...).
OMP(void) _vcomp_fork(int, int count, void(__cdecl *body)(), ...)
{
    void *const outside = region();
    Region inside = {};
    TlsSetValue(slot, &inside);
    const int *const arguments = reinterpret_cast<const int *>(&body) + 1;
    __asm {
        mov esi, esp
        mov ecx, count
        mov edx, arguments
    next:
        test ecx, ecx
        jz ready
        dec ecx
        push dword ptr [edx + ecx * 4]
        jmp next
    ready:
        call body
        mov esp, esi
    }
    TlsSetValue(slot, outside);
}
OMP(void) _vcomp_set_num_threads(int) {}

// The program looks itself whether there is anything to do: after the call it compares the two.
OMP(void) _vcomp_for_static_simple_init(int first, int last, int, int, int *begin, int *end) { *begin = first, *end = last; }
// In pieces: how many there are for this worker, the first of them, how far it is to the next, and where the loop's last piece begins.
OMP(void) _vcomp_for_static_init(int first, int last, int step, int, int *pieces, int *begin, int *end, int *advance, int *last_begin)
{
    *pieces = step < 0 ? last <= first : first <= last;
    *begin = *last_begin = first, *end = last, *advance = 0;
}
OMP(void) _vcomp_for_static_end() {}
// Each loop of the programs that were read counts up and has 0x60 in its kind. Of other kinds it is not known here which way they count, and the
// two ends say it. Such a loop must not be empty.
OMP(void) _vcomp_for_dynamic_init(unsigned kind, int first, int last, int step, int)
{
    Region *const here = region();
    here->first = first, here->last = last;
    here->waiting = (kind & 0x60) != 0x60 || (step < 0 ? last <= first : first <= last);
}
OMP(int) _vcomp_for_dynamic_next(int *begin, int *end)
{
    Region *const here = region();
    if (!here->waiting) return 0;
    *begin = here->first, *end = here->last, here->waiting = 0;
    return 1;
}
OMP(int) _vcomp_single_begin(int) { return 1; }
OMP(void) _vcomp_single_end() {}
OMP(void) _vcomp_barrier() {}
OMP(void) _vcomp_flush(int, ...) {}
OMP(void) _vcomp_atomic_add_i4(long *sum, long more) { _InterlockedExchangeAdd(sum, more); }

// A program may have threads of its own beside OpenMP's, and they must not meet in a critical part either.
static void *made(unsigned size)
{
    void *section = HeapAlloc(GetProcessHeap(), 8, size);
    InitializeCriticalSection(static_cast<Section *>(section));
    return section;
}
static void ended(void *section)
{
    DeleteCriticalSection(static_cast<Section *>(section));
    HeapFree(GetProcessHeap(), 0, section);
}
OMP(void) _vcomp_enter_critsect(void *volatile *place) // the program keeps a pointer for each name, which begins as nothing
{
    if (!*place) {
        void *mine = made(sizeof(Section));
        if (_InterlockedCompareExchangePointer(place, mine, nullptr)) ended(mine);
    }
    EnterCriticalSection(static_cast<Section *>(*place));
}
OMP(void) _vcomp_leave_critsect(Section *section) { LeaveCriticalSection(section); }

// -- omp.h -----------------------------------------------------------------------------------------------------------------------------------
static int adjusts, nests;
OMP(void) omp_set_num_threads(int) {}
OMP(int) omp_get_num_threads() { return 1; }
OMP(int) omp_get_max_threads() { return 1; }
OMP(int) omp_get_thread_num() { return 0; }
OMP(int) omp_get_num_procs() { return 1; }
OMP(int) omp_in_parallel() { return 0; } // a region with one worker does not count
OMP(void) omp_set_dynamic(int on) { adjusts = on != 0; }
OMP(int) omp_get_dynamic() { return adjusts; }
OMP(void) omp_set_nested(int on) { nests = on != 0; }
OMP(int) omp_get_nested() { return nests; }
OMP(double) omp_get_wtick()
{
    long long each_second;
    QueryPerformanceFrequency(&each_second);
    return 1.0 / static_cast<double>(each_second);
}
OMP(double) omp_get_wtime()
{
    long long now, each_second;
    QueryPerformanceCounter(&now), QueryPerformanceFrequency(&each_second);
    return static_cast<double>(now) / static_cast<double>(each_second);
}
// A lock is a pointer in the program. The simple kind cannot be tried again by the thread that has it; the other counts.
struct Lock { Section section; int held; };
OMP(void) omp_init_lock(void **lock) { *lock = made(sizeof(Lock)); }
OMP(void) omp_destroy_lock(void **lock) { ended(*lock), *lock = nullptr; }
OMP(void) omp_set_nest_lock(void **lock)
{
    auto *const l = static_cast<Lock *>(*lock);
    EnterCriticalSection(&l->section), ++l->held;
}
OMP(void) omp_unset_nest_lock(void **lock)
{
    auto *const l = static_cast<Lock *>(*lock);
    --l->held, LeaveCriticalSection(&l->section);
}
OMP(int) omp_test_nest_lock(void **lock)
{
    auto *const l = static_cast<Lock *>(*lock);
    return TryEnterCriticalSection(&l->section) ? ++l->held : 0;
}
OMP(void) omp_init_nest_lock(void **lock) { omp_init_lock(lock); }
OMP(void) omp_destroy_nest_lock(void **lock) { omp_destroy_lock(lock); }
OMP(void) omp_set_lock(void **lock) { omp_set_nest_lock(lock); }
OMP(void) omp_unset_lock(void **lock) { omp_unset_nest_lock(lock); }
OMP(int) omp_test_lock(void **lock)
{
    auto *const l = static_cast<Lock *>(*lock);
    if (!TryEnterCriticalSection(&l->section)) return 0;
    if (!l->held) return l->held = 1;
    LeaveCriticalSection(&l->section); // this thread has it already
    return 0;
}
