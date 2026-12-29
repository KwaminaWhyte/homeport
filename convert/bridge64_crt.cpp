// Microsoft's C library for 64-bit programs that import it: msvcrt, ucrtbase with its api-ms-win-crt-* names, and vcruntime140.
// Here: starting and ending, types, memory and numbers. Text is in bridge64_text.cpp, files and time in bridge64_stdio.cpp.
#include "crt64.h"

#include <cmath>
#include <cstdio>
#include <cstdlib>

extern "C" char **environ;
extern "C" int rr95_rand(void);
extern "C" void rr95_srand(unsigned seed);

int crt_error64(int error) // errno's own numbers, as Windows counts them
{
    switch (error) {
    case EAGAIN: return 11;
    case ENAMETOOLONG: return 38;
    case ENOTEMPTY: return 41;
    case EILSEQ: return 42;
    case EDEADLK: return 36;
    default: return error;
    }
}
int *crt_errno64()
{
    static thread_local int number;
    return &number;
}
static int *own__errno() { return crt_errno64(); }
static DWORD *own___doserrno()
{
    static thread_local DWORD number;
    return &(number = GetLastError());
}
static int own__set_errno(int value) { return *crt_errno64() = value, 0; }
static int own__get_errno(int *out) { return *out = *crt_errno64(), 0; }

// -- Starting: the words of the command line ------------------------------------------------------------

struct Arguments {
    int count = 0;
    char **narrow = nullptr;
    WCHAR **wide = nullptr;
    WCHAR **environment = nullptr;
};
static Arguments &arguments()
{
    static Arguments a = [] {
        Arguments made;
        const std::u16string line = to_wide64(GetCommandLineA(), std::strlen(GetCommandLineA()));
        auto split = reinterpret_cast<WCHAR **(*)(const WCHAR *, int *)>(bridge_address64("CommandLineToArgvW"));
        made.wide = split(reinterpret_cast<const WCHAR *>(line.c_str()), &made.count);
        made.narrow = static_cast<char **>(std::calloc(static_cast<size_t>(made.count) + 1, sizeof(char *)));
        for (int i = 0; i < made.count; ++i) made.narrow[i] = strdup(to_narrow64(made.wide[i], text_length64(made.wide[i])).c_str());
        size_t variables = 0;
        while (environ[variables]) ++variables;
        made.environment = static_cast<WCHAR **>(std::calloc(variables + 1, sizeof(WCHAR *)));
        for (size_t i = 0; i < variables; ++i) made.environment[i] = copy_text64(to_wide64(environ[i], std::strlen(environ[i])));
        return made;
    }();
    return a;
}
static int *own___p___argc() { return &arguments().count; }
static char ***own___p___argv() { return &arguments().narrow; }
static WCHAR ***own___p___wargv() { return &arguments().wide; }
static char ***own___p__environ() { return &environ; }
static WCHAR ***own___p__wenviron() { return &arguments().environment; }
static char **own__get_initial_narrow_environment() { return environ; }
static WCHAR **own__get_initial_wide_environment() { return arguments().environment; }
static int own__configure_narrow_argv(int) { return 0; }
static int own__configure_wide_argv(int) { return 0; }
static int own__initialize_narrow_environment() { return 0; }
static int own__initialize_wide_environment() { return 0; }
template <class T> static T *after_program(T *line) // what WinMain gets: the line without the program's name
{
    bool quoted = false;
    for (; *line && (quoted || (*line != ' ' && *line != '\t')); ++line) if (*line == '"') quoted = !quoted;
    while (*line == ' ' || *line == '\t') ++line;
    return line;
}
static char *own__get_narrow_winmain_command_line() { return after_program(const_cast<char *>(GetCommandLineA())); }
static WCHAR *own__get_wide_winmain_command_line()
{
    static WCHAR *const line = copy_text64(to_wide64(GetCommandLineA(), std::strlen(GetCommandLineA())));
    return after_program(line);
}
static char *narrow_line;
static WCHAR *wide_line;
static char **own___p__acmdln() { return narrow_line = const_cast<char *>(GetCommandLineA()), &narrow_line; }
static WCHAR **own___p__wcmdln() { return wide_line = copy_text64(to_wide64(GetCommandLineA(), std::strlen(GetCommandLineA()))), &wide_line; }
static int own___getmainargs(int *count, char ***words, char ***environment, int, void *)
    { return *count = arguments().count, *words = arguments().narrow, *environment = environ, 0; }
static int own___wgetmainargs(int *count, WCHAR ***words, WCHAR ***environment, int, void *)
    { return *count = arguments().count, *words = arguments().wide, *environment = arguments().environment, 0; }

static void own__initterm(const uint64_t *from, const uint64_t *to) { for (; from < to; ++from) if (*from) guest_callback64(*from, nullptr, 0); }
static int own__initterm_e(const uint64_t *from, const uint64_t *to)
{
    int wrong = 0;
    for (; from < to && !wrong; ++from) if (*from) wrong = static_cast<int>(guest_callback64(*from, nullptr, 0).whole);
    return wrong;
}

// -- Ending: what was to be called then. A program has a table for itself and one for each DLL with its own ----------------

struct OnExit { uint64_t *first, *last, *end; };
static int own__initialize_onexit_table(OnExit *table) { return *table = {}, 0; }
static int own__register_onexit_function(OnExit *table, uint64_t function)
{
    if (table->last == table->end) {
        const auto used = static_cast<size_t>(table->last - table->first), room = used ? used * 2 : 32;
        auto more = static_cast<uint64_t *>(std::realloc(table->first, room * sizeof(uint64_t)));
        if (!more) return -1;
        *table = {more, more + used, more + room};
    }
    return *table->last++ = function, 0;
}
static int own__execute_onexit_table(OnExit *table)
{
    while (table->last != table->first) if (const uint64_t function = *--table->last) guest_callback64(function, nullptr, 0);
    std::free(table->first);
    return *table = {}, 0;
}
static OnExit program_exit;
static int own__crt_atexit(uint64_t function) { return own__register_onexit_function(&program_exit, function); }
static int own__crt_at_quick_exit(uint64_t) { return 0; }
static uint64_t own__onexit(uint64_t function) { return own__crt_atexit(function) ? 0 : function; }
static void own__cexit() { own__execute_onexit_table(&program_exit), std::fflush(nullptr); }
static void own__c_exit() { std::fflush(nullptr); }
static void own_exit(int code) { own__cexit(), ExitProcess(static_cast<UINT>(code)); }
static void own__exit(int code) { std::fflush(nullptr), ExitProcess(static_cast<UINT>(code)); }
static void own_abort() { std::fflush(nullptr), std::fprintf(stderr, "the program called abort\n"), std::_Exit(3); }
static uint64_t terminate_handler;
static uint64_t own_set_terminate(uint64_t function) { return std::exchange(terminate_handler, function); }
static void own_terminate()
{
    if (terminate_handler) guest_callback64(terminate_handler, nullptr, 0);
    own_abort();
}
static void own__amsg_exit(int code) { own__exit(code); }
static void own__purecall() { guest_stop64("it called a method that no class of the object has"); }

// Settings that change nothing here.
static int own__set_app_type(int) { return 0; }
static void own___setusermatherr(uint64_t) {}
static int own__configthreadlocale(int) { return 2; }
static int own__set_new_mode(int) { return 0; }
static uint64_t own__set_new_handler(uint64_t) { return 0; }
static uint64_t own__set_invalid_parameter_handler(uint64_t) { return 0; }
static uint64_t own__set_purecall_handler(uint64_t) { return 0; }
static int own__set_error_mode(int) { return 0; }
static unsigned own__set_abort_behavior(unsigned, unsigned) { return 0; }
static void own__register_thread_local_exe_atexit_callback(uint64_t) {}
static int own__callnewh(size_t) { return 0; }
static void own__invalid_parameter_noinfo() { *crt_errno64() = EINVAL; }
static void own__invalid_parameter_noinfo_noreturn() { own_abort(); }
static void own__lock(int) {} // one thread of the program runs at a time, and never stops in the middle of these
static void own__unlock(int) {}
static uint64_t signal_handlers[32];
static uint64_t own_signal(int number, uint64_t handler) { return number > 0 && number < 32 ? std::exchange(signal_handlers[number], handler) : (*crt_errno64() = EINVAL, ~0ull); }
static int own_raise(int number) // 0 stands for what happens without a handler: the program ends; 1 for nothing
{
    if (number <= 0 || number >= 32) return *crt_errno64() = EINVAL, -1;
    const uint64_t handler = std::exchange(signal_handlers[number], 0);
    if (!handler && number == 22 /* SIGABRT */) own_abort();
    if (!handler) own__exit(3);
    if (handler == 1) return signal_handlers[number] = 1, 0;
    const uint64_t argument = static_cast<uint64_t>(number);
    return guest_callback64(handler, &argument, 1), 0;
}
static void own__assert(const char *what, const char *file, unsigned line) { std::fprintf(stderr, "Assertion failed: %s, file %s, line %u\n", what, file, line), own_abort(); }
static int64_t own__wspawnv(int, const WCHAR *, const WCHAR *const *) { return *crt_errno64() = ENOENT, -1; } // no other program can run
static int64_t own__wspawnve(int, const WCHAR *, const WCHAR *const *, const WCHAR *const *) { return *crt_errno64() = ENOENT, -1; }
static unsigned own__controlfp(unsigned, unsigned) { return 0x8001f; } // all exceptions masked, 53 bits, to nearest
static int own__controlfp_s(unsigned *now, unsigned, unsigned) { return (now ? *now = 0x8001f : 0), 0; }
static unsigned own__clearfp() { return 0; }
static unsigned own__statusfp() { return 0; }
static int own__fpclass(double x)
{
    const bool minus = std::signbit(x);
    switch (std::fpclassify(x)) {
    case FP_NAN: return 2;
    case FP_INFINITE: return minus ? 4 : 0x200;
    case FP_NORMAL: return minus ? 8 : 0x100;
    case FP_SUBNORMAL: return minus ? 0x10 : 0x80;
    default: return minus ? 0x20 : 0x40;
    }
}
static int mode_file, mode_commit;
static int *own___p__fmode() { return &mode_file; }
static int *own___p__commode() { return &mode_commit; }
static int own__set_fmode(int mode) { return mode_file = mode, 0; }
static int own__get_fmode(int *mode) { return *mode = mode_file, 0; }
static int own__seh_filter_exe(uint32_t, EXCEPTION_POINTERS *) { return 0; } // the search goes on, and ends with the program's last filter
static int own__seh_filter_dll(uint32_t, EXCEPTION_POINTERS *) { return 0; }

// -- Types ---------------------------------------------------------------------------------------------------------------------

struct TypeData { char *plain; char name[1]; }; // after the table of methods, in std::type_info
static int own___std_type_info_compare(const TypeData *a, const TypeData *b) { return a == b ? 0 : std::strcmp(a->name + 1, b->name + 1); }
static uint64_t own___std_type_info_hash(const TypeData *type)
{
    uint64_t hash = 14695981039346656037ull;
    for (const char *p = type->name + 1; *p; ++p) hash = (hash ^ static_cast<uint8_t>(*p)) * 1099511628211ull;
    return hash ^ hash >> 32;
}
static const char *own___std_type_info_name(TypeData *type, void *) // .?AVInner@Outer@@ is class Outer::Inner
{
    if (type->plain) return type->plain;
    std::string name = type->name, out;
    const char *kind = name.compare(0, 4, ".?AV") ? name.compare(0, 4, ".?AU") ? nullptr : "struct " : "class ";
    if (kind && name.find('?', 4) == std::string::npos) {
        for (size_t at = 4, next; (next = name.find('@', at)) != std::string::npos && next > at; at = next + 1)
            out = name.substr(at, next - at) + (out.empty() ? "" : "::") + out;
        out = kind + out;
    } else out = name.substr(1);
    return type->plain = strdup(out.c_str());
}
static void own___std_type_info_destroy_list(void *) {}
struct StdException { const char *what; bool owned; };
static void own___std_exception_copy(const StdException *from, StdException *to)
{
    to->owned = from->owned && from->what;
    to->what = to->owned ? strdup(from->what) : from->what;
}
static void own___std_exception_destroy(StdException *e)
{
    if (e->owned) std::free(const_cast<char *>(e->what));
    *e = {nullptr, false};
}

// What a compiler writes about a class with virtual methods; places are counted from the module's start.
struct BaseClass { uint32_t type, contained; int32_t member, table, inside; uint32_t attributes; };
struct Hierarchy { uint32_t signature, attributes, count, bases; };
struct Locator { uint32_t signature, offset, construction; uint32_t type, hierarchy, self; };
struct Object {
    uint64_t whole, image;
    const Locator *locator;
    explicit Object(uint64_t place)
    {
        locator = reinterpret_cast<const Locator *>(M64(M64(place) - 8));
        image = reinterpret_cast<uint64_t>(locator) - locator->self;
        whole = place - locator->offset - (locator->construction ? M32(place - locator->construction) : 0);
    }
    uint64_t place_of(const BaseClass &base) const
    {
        uint64_t at = whole + static_cast<uint64_t>(static_cast<int64_t>(base.member));
        if (base.table >= 0) at += static_cast<uint64_t>(base.table) + static_cast<uint64_t>(static_cast<int64_t>(static_cast<int32_t>(M32(M64(whole + static_cast<uint64_t>(base.table)) + static_cast<uint64_t>(base.inside)))));
        return at;
    }
};
static uint64_t own___RTDynamicCast(uint64_t place, int32_t, const char *from, const char *to, int reference)
{
    if (!place) return 0;
    const Object object(place);
    auto same = [&](uint32_t type, const char *wanted) { return !std::strcmp(reinterpret_cast<const char *>(object.image + type + 16), wanted + 16); };
    auto hierarchy = reinterpret_cast<const Hierarchy *>(object.image + object.locator->hierarchy);
    auto base = [&](uint32_t i) -> const BaseClass & { return *reinterpret_cast<const BaseClass *>(object.image + M32(object.image + hierarchy->bases + 4 * i)); };
    uint64_t beside = 0;
    int found = 0;
    for (uint32_t i = 0; i < hierarchy->count; ++i) {
        const BaseClass &target = base(i);
        if (!same(target.type, to) || target.attributes & 3) continue; // private, or not the only one
        for (uint32_t k = i; k <= i + target.contained; ++k) if (same(base(k).type, from) && object.place_of(base(k)) == place) return object.place_of(target);
        const uint64_t at = object.place_of(target);
        found += at != beside, beside = at;
    }
    if (found == 1) return beside;
    if (reference) guest_stop64("it turned an object into one of a class that it does not have, and std::bad_cast from the library is not made yet");
    return 0;
}
static uint64_t own___RTtypeid(uint64_t place)
{
    const Object object(place);
    return object.image + object.locator->type;
}
static uint64_t own___RTCastToVoid(uint64_t place) { return place ? Object(place).whole : 0; }

// -- Memory ---------------------------------------------------------------------------------------------------------------------------

static void *own__recalloc(void *old, size_t count, size_t size)
{
    size_t total, before = old ? malloc_usable64(old) : 0;
    if (__builtin_mul_overflow(count, size, &total)) return *crt_errno64() = ENOMEM, nullptr;
    auto out = static_cast<char *>(std::realloc(old, total ? total : 1));
    if (out && total > before) std::memset(out + before, 0, total - before);
    return out;
}
static size_t own__msize(void *block) { return malloc_usable64(block); }
static void *own__aligned_malloc(size_t size, size_t alignment)
{
    void *out = nullptr;
    return posix_memalign(&out, std::max<size_t>(alignment, 16), size ? size : 1) ? nullptr : out;
}
static void *own__aligned_realloc(void *old, size_t size, size_t alignment)
{
    void *out = size ? own__aligned_malloc(size, alignment) : nullptr;
    if (out && old) std::memcpy(out, old, std::min(size, malloc_usable64(old)));
    if (out || !size) std::free(old);
    return out;
}
static void own__aligned_free(void *block) { std::free(block); }
static void *made_new(size_t size) { return std::malloc(size ? size : 1); }
static void given_back(void *block) { std::free(block); }
static int own_memcpy_s(void *to, size_t room, const void *from, size_t count)
{
    if (count > room) return std::memset(to, 0, room), ERANGE;
    return std::memmove(to, from, count), 0;
}
static int own_memmove_s(void *to, size_t room, const void *from, size_t count) { return own_memcpy_s(to, room, from, count); }
static int own__memicmp(const char *a, const char *b, size_t count) { return compared64(a, b, count, true, false); }

// -- Sorting, searching and chance ---------------------------------------------------------------------------------------------------------

typedef int (*Compare)(const void *, const void *);
typedef int (*CompareWith)(void *, const void *, const void *);
// A heap sort, which gives every function a last element, even one that contradicts itself.
template <class Less> static void sort(char *base, size_t count, size_t size, Less less)
{
    auto swap = [&](size_t a, size_t b) { std::swap_ranges(base + a * size, base + (a + 1) * size, base + b * size); };
    auto sink = [&](size_t at, size_t end) {
        for (size_t child; (child = at * 2 + 1) < end; at = child) {
            if (child + 1 < end && less(base + child * size, base + (child + 1) * size)) ++child;
            if (!less(base + at * size, base + child * size)) return;
            swap(at, child);
        }
    };
    for (size_t i = count / 2; i-- > 0;) sink(i, count);
    for (size_t end = count; end-- > 1;) swap(0, end), sink(0, end);
}
static void own_qsort(char *base, size_t count, size_t size, Compare compare)
    { sort(base, count, size, [&](const char *a, const char *b) { return compare(a, b) < 0; }); }
static void own_qsort_s(char *base, size_t count, size_t size, CompareWith compare, void *with)
    { sort(base, count, size, [&](const char *a, const char *b) { return compare(with, a, b) < 0; }); }
static const void *own_bsearch(const void *key, const char *base, size_t count, size_t size, Compare compare)
{
    for (size_t low = 0, high = count; low < high;) {
        const size_t middle = (low + high) / 2;
        const int order = compare(key, base + middle * size);
        if (!order) return base + middle * size;
        if (order < 0) high = middle; else low = middle + 1;
    }
    return nullptr;
}
static int own_rand() { return rr95_rand(); }
static void own_srand(unsigned seed) { rr95_srand(seed); }
static int own_rand_s(unsigned *out) { return arc4random_buf(out, sizeof *out), 0; }
static int own_abs(int x) { return x < 0 ? static_cast<int>(0u - static_cast<unsigned>(x)) : x; }
static int64_t own_llabs(int64_t x) { return x < 0 ? static_cast<int64_t>(0ull - static_cast<uint64_t>(x)) : x; }
struct Div { int quotient, rest; };
static Div own_div(int a, int b) { return {a / b, a % b}; }
static unsigned own__rotl(unsigned x, int n) { return x << (n & 31) | x >> (-n & 31); }
static unsigned own__rotr(unsigned x, int n) { return x >> (n & 31) | x << (-n & 31); }
static uint64_t own__rotl64(uint64_t x, int n) { return x << (n & 63) | x >> (-n & 63); }
static uint64_t own__rotr64(uint64_t x, int n) { return x >> (n & 63) | x << (-n & 63); }
static unsigned own__byteswap_ulong(unsigned x) { return __builtin_bswap32(x); }
static uint16_t own__byteswap_ushort(uint16_t x) { return __builtin_bswap16(x); }
static uint64_t own__byteswap_uint64(uint64_t x) { return __builtin_bswap64(x); }

// -- The environment ---------------------------------------------------------------------------------------------------------------------------

static WCHAR *own__wgetenv(const WCHAR *name)
{
    const char *value = std::getenv(to_narrow64(name, text_length64(name)).c_str());
    return value ? copy_text64(to_wide64(value, std::strlen(value))) : nullptr; // the program may keep it
}
static int own_getenv_s(size_t *needed, char *out, size_t room, const char *name)
{
    const char *value = std::getenv(name);
    *needed = value ? std::strlen(value) + 1 : 0;
    if (!value) return (room ? *out = 0 : 0), 0;
    return *needed > room ? ERANGE : (std::memcpy(out, value, *needed), 0);
}
static int own__dupenv_s(char **out, size_t *needed, const char *name)
{
    const char *value = std::getenv(name);
    if (needed) *needed = value ? std::strlen(value) + 1 : 0;
    return *out = value ? strdup(value) : nullptr, 0;
}
static int own__putenv(const char *text)
{
    const std::string all = text;
    const size_t is = all.find('=');
    if (is == std::string::npos) return -1;
    return is + 1 == all.size() ? unsetenv(all.substr(0, is).c_str()) : setenv(all.substr(0, is).c_str(), all.c_str() + is + 1, 1);
}
static int own__wputenv(const WCHAR *text) { return own__putenv(to_narrow64(text, text_length64(text)).c_str()); }
static int own__putenv_s(const char *name, const char *value) { return *value ? setenv(name, value, 1) : unsetenv(name); }

#define SAME64(name, other) {name, automatic64<&other>, reinterpret_cast<const void *>(&other)}
#define MATH1(name) {#name, automatic64<static_cast<double (*)(double)>(&::name)>, reinterpret_cast<const void *>(static_cast<double (*)(double)>(&::name))}, \
    {#name "f", automatic64<static_cast<float (*)(float)>(&::name##f)>, reinterpret_cast<const void *>(static_cast<float (*)(float)>(&::name##f))}
#define MATH2(name) {#name, automatic64<static_cast<double (*)(double, double)>(&::name)>, reinterpret_cast<const void *>(static_cast<double (*)(double, double)>(&::name))}, \
    {#name "f", automatic64<static_cast<float (*)(float, float)>(&::name##f)>, reinterpret_cast<const void *>(static_cast<float (*)(float, float)>(&::name##f))}
static double own_modf(double x, double *whole) { return std::modf(x, whole); }
static float own_modff(float x, float *whole) { return std::modf(x, whole); }
static double own_frexp(double x, int *power) { return std::frexp(x, power); }
static double own_ldexp(double x, int power) { return std::ldexp(x, power); }
static float own_ldexpf(float x, int power) { return std::ldexp(x, power); }
static double own__hypot(double x, double y) { return std::hypot(x, y); }
static float own__hypotf(float x, float y) { return std::hypot(x, y); }
static double own__copysign(double x, double y) { return std::copysign(x, y); }
static int own__finite(double x) { return std::isfinite(x); }
static int own__isnan(double x) { return std::isnan(x); }
static int own__dsign(double x) { return std::signbit(x) ? 0x8000 : 0; }
static int own__fdsign(float x) { return std::signbit(x) ? 0x8000 : 0; }
static short own__dclass(double x) { return static_cast<short>(std::isnan(x) ? 2 : std::isinf(x) ? 1 : x == 0 ? 0 : std::isnormal(x) ? -1 : -2); }
static short own__fdclass(float x) { return static_cast<short>(std::isnan(x) ? 2 : std::isinf(x) ? 1 : x == 0 ? 0 : std::isnormal(x) ? -1 : -2); }
static int own_lround(double x) { return static_cast<int>(std::lround(x)); }
static int own_lroundf(float x) { return static_cast<int>(std::lround(x)); }
static int own_lrint(double x) { return static_cast<int>(std::lrint(x)); }
static int64_t own_llround(double x) { return std::llround(x); }
static int64_t own_llrint(double x) { return std::llrint(x); }

static double own__nextafter(double x, double y) { return std::nextafter(x, y); }
static double own__chgsign(double x) { return -x; }
static int own__finitef(float x) { return std::isfinite(x); }
static int own__isnanf(float x) { return std::isnan(x); }
static short own__dtest(const double *x) { return own__dclass(*x); }
static short own__fdtest(const float *x) { return own__fdclass(*x); }
static double own_logb(double x) { return std::logb(x); }
static float own_logbf(float x) { return std::logb(x); }
static int own_ilogb(double x) { return std::ilogb(x); }
static double own_scalbn(double x, int power) { return std::scalbn(x, power); }
static float own_scalbnf(float x, int power) { return std::scalbn(x, power); }
static double own_remquo(double x, double y, int *part) { return std::remquo(x, y, part); }
static double own_nan(const char *) { return std::nan(""); }
static double own_fma(double x, double y, double z) { return std::fma(x, y, z); }
static float own_fmaf(float x, float y, float z) { return std::fma(x, y, z); }
static int own_lrintf(float x) { return static_cast<int>(std::lrint(x)); }
static int64_t own_llroundf(float x) { return std::llround(x); }
static int64_t own_llrintf(float x) { return std::llrint(x); }
struct LongDiv { int64_t quotient, rest; };
static LongDiv own_lldiv(int64_t a, int64_t b) { return {a / b, a % b}; }
static const void *own__lfind(const void *key, const char *base, unsigned *count, unsigned size, Compare compare)
{
    for (size_t i = 0; i < *count; ++i) if (!compare(key, base + i * size)) return base + i * size;
    return nullptr;
}
static int own__getpid() { return static_cast<int>(GetCurrentProcessId()); }
static int own__resetstkoflw() { return 1; }
static int own_system(const char *command) { return command ? crt_error64(ENOENT) : 0; } // there is no command line to run it
static void own__wassert(const WCHAR *what, const WCHAR *file, unsigned line) { guest_stop64("%s (%s, line %u) is not true, says the program", narrow64(what).c_str(), narrow64(file).c_str(), line); }

static int own___lconv_init() { return 0; }
static char *initial_line;
void crt_start64() { initial_line = const_cast<char *>(GetCommandLineA()); }

BRIDGE_TABLE64(guest_crt64) {
    OWN64(_errno), OWN64(__doserrno), OWN64(_set_errno), OWN64(_get_errno), OWN64(__p___argc), OWN64(__p___argv), OWN64(__p___wargv), OWN64(__p__environ),
    OWN64(__p__wenviron), OWN64(_get_initial_narrow_environment), OWN64(_get_initial_wide_environment), OWN64(_configure_narrow_argv), OWN64(_configure_wide_argv),
    OWN64(_initialize_narrow_environment), OWN64(_initialize_wide_environment), OWN64(_get_narrow_winmain_command_line), OWN64(_get_wide_winmain_command_line),
    OWN64(__p__acmdln), OWN64(__p__wcmdln), OWN64(__getmainargs), OWN64(__wgetmainargs), DATA64(_acmdln, &initial_line), OWN64(_initterm), OWN64(_initterm_e),
    OWN64(_initialize_onexit_table), OWN64(_register_onexit_function), OWN64(_execute_onexit_table), OWN64(_crt_atexit), SAME64("atexit", own__crt_atexit),
    OWN64(_crt_at_quick_exit), OWN64(_onexit), OWN64(_cexit), OWN64(_c_exit), OWN64(exit), OWN64(_exit), SAME64("_Exit", own__exit), SAME64("quick_exit", own__exit),
    OWN64(abort), OWN64(terminate), SAME64("__std_terminate", own_terminate), SAME64("?terminate@@YAXXZ", own_terminate), OWN64(set_terminate), OWN64(_amsg_exit),
    OWN64(_purecall), OWN64(_set_app_type), SAME64("__set_app_type", own__set_app_type), OWN64(__setusermatherr), OWN64(_configthreadlocale), OWN64(_set_new_mode),
    OWN64(_set_new_handler), OWN64(_set_invalid_parameter_handler), OWN64(_set_purecall_handler), OWN64(_set_error_mode), OWN64(_set_abort_behavior),
    OWN64(_register_thread_local_exe_atexit_callback), OWN64(_callnewh), OWN64(_invalid_parameter_noinfo), OWN64(_invalid_parameter_noinfo_noreturn), OWN64(_lock),
    OWN64(_unlock), OWN64(signal), OWN64(raise), OWN64(_assert), OWN64(_wspawnv), OWN64(_wspawnve), SAME64("_wspawnvp", own__wspawnv), SAME64("_wspawnvpe", own__wspawnve),
    OWN64(_controlfp), SAME64("_control87", own__controlfp), OWN64(_controlfp_s), OWN64(_clearfp), OWN64(_statusfp), OWN64(_fpclass),
    OWN64(__p__fmode), OWN64(__p__commode), OWN64(_set_fmode), OWN64(_get_fmode), DATA64(_fmode, &mode_file), DATA64(_commode, &mode_commit), OWN64(__lconv_init),
    OWN64(_seh_filter_exe), SAME64("_XcptFilter", own__seh_filter_exe), OWN64(_seh_filter_dll), OWN64(__std_type_info_compare), OWN64(__std_type_info_hash),
    OWN64(__std_type_info_name), OWN64(__std_type_info_destroy_list), OWN64(__std_exception_copy), OWN64(__std_exception_destroy), OWN64(__RTDynamicCast),
    OWN64(__RTtypeid), OWN64(__RTCastToVoid), CALL64(malloc), CALL64(calloc), CALL64(realloc), CALL64(free), SAME64("_malloc_base", malloc), SAME64("_free_base", free),
    SAME64("_calloc_base", calloc), OWN64(_recalloc), OWN64(_msize), OWN64(_aligned_malloc), OWN64(_aligned_realloc), OWN64(_aligned_free),
    SAME64("??2@YAPEAX_K@Z", made_new), SAME64("??_U@YAPEAX_K@Z", made_new), SAME64("??3@YAXPEAX@Z", given_back), SAME64("??_V@YAXPEAX@Z", given_back),
    CALL64(memcpy), CALL64(memmove), CALL64(memset), CALL64(memcmp), OWN64(memcpy_s), OWN64(memmove_s), OWN64(_memicmp), OWN64(qsort), OWN64(qsort_s), OWN64(bsearch),
    OWN64(rand), OWN64(srand), OWN64(rand_s), OWN64(abs), SAME64("labs", own_abs), OWN64(llabs), SAME64("_abs64", own_llabs), OWN64(div), SAME64("ldiv", own_div),
    OWN64(_rotl), OWN64(_rotr), OWN64(_rotl64), OWN64(_rotr64), OWN64(_byteswap_ulong), OWN64(_byteswap_ushort), OWN64(_byteswap_uint64), CALL64(getenv), OWN64(_wgetenv),
    OWN64(getenv_s), OWN64(_dupenv_s), OWN64(_putenv), OWN64(_wputenv), OWN64(_putenv_s), MATH1(sin), MATH1(cos), MATH1(tan), MATH1(asin), MATH1(acos), MATH1(atan), MATH1(sinh),
    MATH1(cosh), MATH1(tanh), MATH1(asinh), MATH1(acosh), MATH1(atanh), MATH1(exp), MATH1(exp2), MATH1(expm1), MATH1(log), MATH1(log2), MATH1(log10), MATH1(log1p),
    MATH1(sqrt), MATH1(cbrt), MATH1(ceil), MATH1(floor), MATH1(trunc), MATH1(round), MATH1(rint), MATH1(nearbyint), MATH1(fabs), MATH1(erf), MATH1(erfc),
    MATH1(tgamma), MATH1(lgamma), MATH2(atan2), MATH2(pow), MATH2(fmod), MATH2(remainder), MATH2(fmax), MATH2(fmin), MATH2(fdim), MATH2(copysign), MATH2(hypot),
    MATH2(nextafter), OWN64(modf), OWN64(modff), OWN64(frexp), OWN64(ldexp), OWN64(ldexpf), OWN64(_hypot), OWN64(_hypotf), OWN64(_copysign), OWN64(_finite),
    OWN64(_isnan), OWN64(_dsign), OWN64(_fdsign), OWN64(_dclass), OWN64(_fdclass), OWN64(lround), OWN64(lroundf), OWN64(lrint), OWN64(llround), OWN64(llrint),
    OWN64(_nextafter), OWN64(_chgsign), OWN64(_finitef), OWN64(_isnanf), OWN64(_dtest), OWN64(_fdtest), SAME64("_ldsign", own__dsign), SAME64("_ldclass", own__dclass),
    SAME64("_ldtest", own__dtest), OWN64(logb), OWN64(logbf), SAME64("_logb", own_logb), OWN64(ilogb), OWN64(scalbn), OWN64(scalbnf), SAME64("scalbln", own_scalbn),
    OWN64(remquo), OWN64(nan), OWN64(fma), OWN64(fmaf), OWN64(lrintf), OWN64(llroundf), OWN64(llrintf), OWN64(lldiv), OWN64(_lfind), OWN64(_getpid), OWN64(_resetstkoflw),
    OWN64(system), OWN64(_wassert),
    {nullptr, nullptr, nullptr},
};
