// What Visual C++ 2008 makes of "#pragma omp", as it stands in an open source program (GraphicsMagick 1.3.36), run with our vcomp90.dll.
#define VCOMP(type) extern "C" __declspec(dllimport) type __cdecl
#define WINDOWS(type) extern "C" __declspec(dllimport) type __stdcall
VCOMP(void) _vcomp_fork(int, int, void *, ...);
VCOMP(void) _vcomp_for_static_simple_init(int, int, int, int, int *, int *);
VCOMP(void) _vcomp_for_static_init(int, int, int, int, int *, int *, int *, int *, int *);
VCOMP(void) _vcomp_for_static_end();
VCOMP(void) _vcomp_for_dynamic_init(unsigned, int, int, int, int);
VCOMP(int) _vcomp_for_dynamic_next(int *, int *);
VCOMP(int) _vcomp_single_begin(int);
VCOMP(void) _vcomp_single_end();
VCOMP(void) _vcomp_barrier();
VCOMP(void) _vcomp_flush(int, ...);
VCOMP(void) _vcomp_atomic_add_i4(int *, int);
VCOMP(void) _vcomp_enter_critsect(void **);
VCOMP(void) _vcomp_leave_critsect(void *);
VCOMP(void) omp_set_num_threads(int);
VCOMP(int) omp_get_num_threads();
VCOMP(int) omp_get_max_threads();
VCOMP(int) omp_get_thread_num();
VCOMP(int) omp_in_parallel();
VCOMP(double) omp_get_wtime();
VCOMP(void) omp_init_lock(void **);
VCOMP(void) omp_destroy_lock(void **);
VCOMP(void) omp_set_lock(void **);
VCOMP(void) omp_unset_lock(void **);
VCOMP(int) omp_test_lock(void **);
VCOMP(void) omp_set_nest_lock(void **);
VCOMP(void) omp_unset_nest_lock(void **);
VCOMP(int) omp_test_nest_lock(void **);
VCOMP(unsigned) fwrite(const void *, unsigned, unsigned, void *); // of the C library
VCOMP(char *) __p__iob();
VCOMP(void) exit(int);
WINDOWS(void *) CreateThread(void *, unsigned long, unsigned long(__stdcall *)(void *), void *, unsigned long, unsigned long *);
WINDOWS(unsigned long) WaitForSingleObject(void *, unsigned long);
WINDOWS(int) CloseHandle(void *);
WINDOWS(void) Sleep(unsigned long);
extern "C" int _fltused = 0;

static int failures;
static void say(const char *text)
{
    unsigned size = 0;
    while (text[size]) ++size;
    fwrite(text, 1, size, __p__iob() + 32); // stdout
}
#define CHECK(what) ((what) ? void() : (++failures, say("FAILED: " #what "\n")))

static int seen[16], calls;
static void clear() { for (int &n : seen) n = 0; }
static bool each_once(int from, int to)
{
    bool right = true;
    for (int i = 0; i < 16; ++i) right &= seen[i] == (i >= from && i < to);
    return right;
}
static void __cdecl plain(int a, int *b, int c) { calls += a + c, *b += 7; }
static void __cdecl nothing() { ++calls; }

static void __cdecl simple(int count)
{
    int begin, end;
    if (count <= 0) return;
    _vcomp_for_static_simple_init(0, count - 1, 1, 1, &begin, &end);
    for (int i = begin; i <= end; ++i) _vcomp_atomic_add_i4(&seen[i], 1);
    _vcomp_for_static_end();
}
static void __cdecl pieces(int count, int size)
{
    int left, begin, end, advance, last_begin;
    _vcomp_for_static_init(0, count - 1, 1, size, &left, &begin, &end, &advance, &last_begin);
    for (; left; --left, begin += advance, end += advance) {
        if (begin == last_begin) end = count - 1;
        for (int i = begin; i <= end; ++i) ++seen[i];
    }
    _vcomp_for_static_end();
}
static void __cdecl handed_out(int first, int last, int deeper)
{
    int begin, end;
    _vcomp_for_dynamic_init(0x63, first, last, 1, 1);
    while (_vcomp_for_dynamic_next(&begin, &end)) {
        int i = begin;
        do { // the compiler's loop does not look first
            ++seen[i];
            if (deeper) _vcomp_fork(1, 3, reinterpret_cast<void *>(handed_out), 8 + i, 8 + i, 0); // must not end the outer loop
        } while (++i <= end);
    }
}
static void *part, *lock;
static int inside, most, sum;
static void meet()
{
    for (int i = 0; i < 20; ++i) {
        _vcomp_enter_critsect(&part);
        if (++inside > most) most = inside;
        const int before = sum;
        if (i % 4 == 0) Sleep(1);
        sum = before + 1;
        --inside;
        _vcomp_leave_critsect(part);
    }
}
static unsigned long __stdcall other(void *)
{
    meet();
    int got = omp_test_lock(&lock), nested = omp_get_thread_num();
    handed_out(4, 7, 0); // a loop outside of any region, in a thread of the program's own
    return got * 10 + nested;
}
WINDOWS(int) GetExitCodeThread(void *, unsigned long *);

extern "C" void __stdcall start()
{
    int b = 1;
    _vcomp_fork(1, 3, reinterpret_cast<void *>(plain), 40, &b, 2), _vcomp_fork(0, 0, reinterpret_cast<void *>(nothing));
    CHECK(calls == 43 && b == 8);
    _vcomp_fork(1, 1, reinterpret_cast<void *>(simple), 9);
    CHECK(each_once(0, 9));
    clear(), _vcomp_fork(1, 1, reinterpret_cast<void *>(simple), 0);
    CHECK(each_once(0, 0));
    _vcomp_fork(1, 2, reinterpret_cast<void *>(pieces), 10, 4);
    CHECK(each_once(0, 10));
    clear(), _vcomp_fork(1, 2, reinterpret_cast<void *>(pieces), 0, 4);
    CHECK(each_once(0, 0));
    _vcomp_fork(1, 3, reinterpret_cast<void *>(handed_out), 2, 11, 0);
    CHECK(each_once(2, 12));
    clear(), _vcomp_fork(1, 3, reinterpret_cast<void *>(handed_out), 0, -1, 0);
    CHECK(each_once(0, 0));
    _vcomp_fork(1, 3, reinterpret_cast<void *>(handed_out), 0, 7, 1);
    CHECK(each_once(0, 16));

    omp_set_num_threads(4);
    CHECK(omp_get_num_threads() == 1 && omp_get_max_threads() == 1 && omp_get_thread_num() == 0 && !omp_in_parallel());
    CHECK(_vcomp_single_begin(1));
    _vcomp_single_end(), _vcomp_barrier(), _vcomp_flush(1, &b, 4);
    const double before = omp_get_wtime();
    Sleep(20);
    const double passed = omp_get_wtime() - before;
    CHECK(passed > 0.015 && passed < 10);

    clear();
    omp_init_lock(&lock), omp_set_lock(&lock);
    CHECK(!omp_test_lock(&lock));
    void *thread = CreateThread(nullptr, 0, other, nullptr, 0, nullptr);
    meet();
    WaitForSingleObject(thread, 0xffffffff);
    unsigned long said = 9;
    CHECK(GetExitCodeThread(thread, &said) && said == 0); // the lock was not to be had
    CloseHandle(thread);
    CHECK(most == 1 && sum == 40 && each_once(4, 8));
    omp_unset_lock(&lock);
    CHECK(omp_test_lock(&lock) == 1);
    omp_unset_lock(&lock), omp_destroy_lock(&lock);
    omp_init_lock(&lock), omp_set_nest_lock(&lock);
    CHECK(omp_test_nest_lock(&lock) == 2);
    omp_unset_nest_lock(&lock), omp_unset_nest_lock(&lock), omp_destroy_lock(&lock);

    say(failures ? "some FAILED\n" : "all passed\n");
    exit(failures != 0);
}
