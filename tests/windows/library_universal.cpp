// What only the newer C library has, for 32-bit programs that import it from ucrtbase.dll.
#include "report.h"
#include <stdarg.h>

typedef long long i64;
typedef unsigned long long u64;
typedef unsigned short u16;
struct File { u32 words[8]; };
struct Tm { int second, minute, hour, day, month, year, weekday, yearday, summer; };
struct Stat { u32 drive; u16 number, mode; short links, user, group; u32 device; int size; i64 read, written, made; };
struct Found { u32 attributes; i64 made, read, written; int size; char name[260]; };
struct OnExit { void *first, *last, *end; };
struct FloatSettings { u32 control, status; };
struct Conventions { const char *point, *texts[9]; char numbers[8]; const wchar_t *wide_point, *wide_texts[7]; };
API const Conventions *localeconv();
API void **__pxcptinfoptrs();
API void (__cdecl *signal(int, void (__cdecl *)(int)))(int);
API int raise(int);
API File *__acrt_iob_func(u32);
API int *__p___argc(), *_errno(), *__p__commode();
API char ***__p___argv(), **_get_initial_narrow_environment(), *_get_narrow_winmain_command_line();
API int _configure_narrow_argv(int), _initialize_narrow_environment(), _crt_atexit(void (*)()), _initialize_onexit_table(OnExit *), _register_onexit_function(OnExit *, int (*)()), _execute_onexit_table(OnExit *), _set_new_mode(int);
API int __stdio_common_vfprintf(u64, File *, const char *, void *, va_list), __stdio_common_vsprintf(u64, char *, u32, const char *, void *, va_list), __stdio_common_vsscanf(u64, const char *, u32, const char *, void *, va_list),
    __stdio_common_vswprintf(u64, wchar_t *, u32, const wchar_t *, void *, va_list), __stdio_common_vsnprintf_s(u64, char *, u32, u32, const char *, void *, va_list);
API int fclose(File *), fgetc(File *), fseek(File *, int, int), _get_stream_buffer_pointers(File *, char ***, char ***, int **), _wsopen_dispatch(const wchar_t *, int, int, int, int *, int), _close(int), _stat64i32(const char *, Stat *),
    _findnext64i32(int, Found *), _findclose(int), _unlink(const char *), fopen_s(File **, const char *, const char *);
API int _findfirst64i32(const char *, Found *);
API u32 fread(void *, u32, u32, File *), _Strftime(char *, u32, const char *, const Tm *, void *);
API i64 _time64(i64 *), strtoll(const char *, char **, int), llround(double), _mktime64(Tm *);
API int _localtime64_s(Tm *, const i64 *), lround(double), _dclass(double), _dtest(double *), fegetenv(FloatSettings *), fesetenv(const FloatSettings *), fesetround(int), strcmp(const char *, const char *), _wcsicmp_l(const wchar_t *, const wchar_t *, void *),
    wcstombs_s(u32 *, char *, u32, const wchar_t *, u32), strncpy_s(char *, u32, const char *, u32);
API float strtof(const char *, char **), sinf(float), powf(float, float), roundf(float);
API double round(double), trunc(double), log2(double), _difftime64(i64, i64);
API char *_gcvt(double, int, char *), *_fcvt(double, int, int *, int *), *_ecvt(double, int, int *, int *), *_Getdays(), *strchr(const char *, int);
API void free(void *);
API void *malloc(u32);
API __declspec(noreturn) void exit(int);
extern "C" void __libm_sse2_exp(), __libm_sse2_powf(), _libm_sse2_sqrt_precise();
extern "C" int _fltused = 0;
#pragma function(memset, memcpy, strcmp, strchr)
extern "C" void *memset(void *to, int value, u32 n) { for (u32 i = 0; i < n; ++i) ((volatile char *)to)[i] = (char)value; return to; }
extern "C" void *memcpy(void *to, const void *from, u32 n) { for (u32 i = 0; i < n; ++i) ((volatile char *)to)[i] = ((const char *)from)[i]; return to; }

static bool same(const char *a, const char *b) { return !strcmp(a, b); }
static const u64 STANDARD = 2, NARROW_IS_NARROW = 4;
static int print(char *out, u32 room, const char *format, ...)
{
    va_list rest;
    va_start(rest, format);
    const int made = __stdio_common_vsprintf(STANDARD, out, room, format, nullptr, rest);
    va_end(rest);
    return made;
}
static int print_wide(wchar_t *out, u32 room, const wchar_t *format, ...)
{
    va_list rest;
    va_start(rest, format);
    const int made = __stdio_common_vswprintf(STANDARD | NARROW_IS_NARROW, out, room, format, nullptr, rest);
    va_end(rest);
    return made;
}
static int print_part(char *out, u32 room, u32 most, const char *format, ...)
{
    va_list rest;
    va_start(rest, format);
    const int made = __stdio_common_vsnprintf_s(0, out, room, most, format, nullptr, rest);
    va_end(rest);
    return made;
}
static int print_file(File *file, const char *format, ...)
{
    va_list rest;
    va_start(rest, format);
    const int made = __stdio_common_vfprintf(0, file, format, nullptr, rest);
    va_end(rest);
    return made;
}
static int scan(const char *text, const char *format, ...)
{
    va_list rest;
    va_start(rest, format);
    const int found = __stdio_common_vsscanf(0, text, ~0u, format, nullptr, rest);
    va_end(rest);
    return found;
}

static void formats()
{
    char text[100];
    wchar_t wide[50];
    const double huge = 1e300 * *(volatile double *)&(const double &)1e300;
    say("formats", print(text, 100, "%d|%.2f|%lld|%s|%zu|%e|%f", -5, 2.345678, 6000000000ll, "text", 7u, 12345.678, huge) == 42 && same(text, "-5|2.35|6000000000|text|7|1.234568e+04|inf"));
    say("the length that is needed", print(nullptr, 0, "%05d", 42) == 5 && print(text, 3, "abcdef") == 6 && same(text, "ab"));
    say("as much as fits", print_part(text, 4, ~0u, "abcdef") == -1 && same(text, "abc") && print_part(text, 10, 2, "%s", "xyz") == -1 && same(text, "xy"));
    say("wide", print_wide(wide, 50, L"%s-%d", L"wide", 3) == 6 && !_wcsicmp_l(wide, L"WIDE-3", nullptr));
    int a = 0;
    double b = 0;
    say("reading", scan("17 2.5", "%d %lf", &a, &b) == 2 && a == 17 && b == 2.5 && strtoll("-9000000000", nullptr, 10) == -9000000000ll && strtof("1.5", nullptr) == 1.5f);
    int point = 0, below = 0;
    say("digits", same(_gcvt(5, 6, text), "5.") && same(_gcvt(0.25, 6, text), "0.25") && same(_ecvt(-123.456, 4, &point, &below), "1235") && point == 3 && below && same(_fcvt(0.0123, 4, &point, &below), "123") && point == -1 && !below);
    u32 made = 0;
    say("the checked forms", !wcstombs_s(&made, text, 100, L"four", ~0u) && made == 5 && same(text, "four") && strncpy_s(text, 3, "abcdef", ~0u) == 80 && same(text, "ab"));
    const Conventions *const c = localeconv();
    bool empty = true;
    for (const char *one : c->texts) empty = empty && !*one;
    for (const wchar_t *one : c->wide_texts) empty = empty && !*one;
    say("localeconv, with its wide texts", same(c->point, ".") && c->wide_point[0] == '.' && !c->wide_point[1] && empty && c->numbers[0] == 127 && c->numbers[7] == 127);
}

static double raised(double value) // the number is in xmm0, and so is the answer
{
    __asm {
        movsd xmm0, value
        call __libm_sse2_exp
        movsd value, xmm0
    }
    return value;
}
static double root(double value)
{
    __asm {
        movsd xmm0, value
        call _libm_sse2_sqrt_precise
        movsd value, xmm0
    }
    return value;
}
static float power(float a, float b)
{
    __asm {
        movss xmm0, a
        movss xmm1, b
        call __libm_sse2_powf
        movss a, xmm0
    }
    return a;
}
static void numbers()
{
    float (*volatile sine)(float) = sinf, (*volatile power_of)(float, float) = powf, (*volatile nearest)(float) = roundf;
    double (*volatile whole)(double) = round, (*volatile cut)(double) = trunc, (*volatile bits)(double) = log2;
    double tiny = 1e-310;
    say("numbers of 32 bits", sine(0) == 0 && power_of(2, 5) == 32 && nearest(2.5f) == 3);
    say("rounding", whole(-2.5) == -3 && cut(-2.9) == -2 && lround(2.5) == 3 && llround(-5000000000.4) == -5000000000ll && bits(8.0) == 3);
    say("numbers in xmm registers", raised(0) == 1 && root(49) == 7 && power(3, 2) == 9);
    say("kinds of numbers", _dclass(1.0) == -1 && _dclass(0.0) == 0 && _dtest(&tiny) == -2);
    FloatSettings before;
    volatile double number = 2.1;
    int up;
    fegetenv(&before), fesetround(0x200);
    __asm {
        fld number
        fistp up
    }
    fesetenv(&before);
    int down;
    __asm {
        fld number
        fistp down
    }
    say("fesetround and fesetenv", up == 3 && down == 2);
}

static void files()
{
    File *file = nullptr;
    say("fopen_s", !fopen_s(&file, "universal.txt", "w") && print_file(file, "%s\n", "line") == 5 && !fclose(file) && fopen_s(&file, "none/none.txt", "r") == 2 && !file);
    fopen_s(&file, "universal.txt", "rb");
    char **base = nullptr, **next = nullptr;
    int *left = nullptr;
    say("a FILE's buffer looks empty", !_get_stream_buffer_pointers(file, &base, &next, &left) && base && next && left && !*base && !*next && !*left && fgetc(file) == 'l' && !*left);
    fclose(file);
    Stat s = {};
    say("_stat64i32", !_stat64i32("universal.txt", &s) && s.size == 6 && s.written > 1700000000);
    Found found;
    const int search = _findfirst64i32("universal.*", &found);
    say("_findfirst64i32", search != -1 && same(found.name, "universal.txt") && found.size == 6 && found.written > 1700000000 && _findnext64i32(search, &found) == -1 && !_findclose(search));
    int number = -1;
    say("_wsopen_dispatch", !_wsopen_dispatch(L"universal.txt", 0, 0x40, 0, &number, 1) && number > 2 && !_close(number) && !_unlink("universal.txt"));
    const i64 then = 951782400;
    Tm t;
    char text[40];
    say("times there and back", !_localtime64_s(&t, &then) && _mktime64(&t) == then);
    say("a time as text", _Strftime(text, 40, "%Y", &t, nullptr) == 4 && same(text, "2000"));
    say("time between", _difftime64(_time64(nullptr), 946000000) > 0 && _difftime64(5, 7) == -2);
    char *days = _Getdays();
    say("_Getdays", days[0] == ':' && days[1] == 'S' && strchr(days, 'F'));
    free(days);
}

static int called;
static int count_call() { return ++called; }
static void last() { OutputDebugStringA(called == 40 ? "ok      _crt_atexit\n" : "FAILED  _crt_atexit\n"); }
static void **found_at;
static void __cdecl on_signal(int) { found_at = __pxcptinfoptrs(); }
extern "C" void start()
{
    _configure_narrow_argv(1), _initialize_narrow_environment(), _set_new_mode(0);
    char *line = _get_narrow_winmain_command_line();
    say("starting", *__p___argc() >= 1 && (*__p___argv())[0][0] && _get_initial_narrow_environment()[0] && line && !*__p__commode());
    formats();
    numbers();
    files();
    OnExit table = {};
    _initialize_onexit_table(&table);
    for (int i = 0; i < 40; ++i) _register_onexit_function(&table, count_call);
    _execute_onexit_table(&table);
    say("a table of exit functions", called == 40 && !table.first);
    signal(2, on_signal), raise(2);
    say("a raised signal has no fault to tell of", found_at && !*found_at);
    _crt_atexit(last);
    print_file(__acrt_iob_func(1), "to standard output\n");
    exit(failures);
}
