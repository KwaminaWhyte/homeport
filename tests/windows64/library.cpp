// A program that has Microsoft's C library in DLLs of its own: the functions it imports from there.
#include "own_folder.h"
#include <stdarg.h>

typedef long long i64;
struct File;
struct Tm { int second, minute, hour, day, month, year, weekday, yearday, summer; };
struct Stat { u32 drive; u16 number, mode; short links, user, group; u32 device; int size; i64 read, written, made; };
struct Found { u32 attributes; i64 made, read, written; int size; char name[260]; };
struct OnExit { void *first, *last, *end; };
API File *__acrt_iob_func(u32);
API int *__p___argc();
API char ***__p___argv();
API int __stdio_common_vfprintf(u64, File *, const char *, void *, va_list);
API int __stdio_common_vsnprintf_s(u64, char *, u64, u64, const char *, void *, va_list);
API int __stdio_common_vsprintf(u64, char *, u64, const char *, void *, va_list);
API int __stdio_common_vsscanf(u64, const char *, u64, const char *, void *, va_list);
API int __stdio_common_vswprintf(u64, wchar_t *, u64, const wchar_t *, void *, va_list);
API void _aligned_free(void *);
API void *_aligned_malloc(u64, u64);
API int _crt_atexit(void (*)());
API int *_errno();
API int _execute_onexit_table(OnExit *);
API int _findclose(i64);
API i64 _findfirst64i32(const char *, Found *);
API int _findnext64i32(i64, Found *);
API char *_fullpath(char *, const char *, u64);
API Tm *_gmtime64(const i64 *);
API int _i64toa_s(i64, char *, u64, int);
API int _initialize_onexit_table(OnExit *);
API void _initterm(void (**)(), void (**)());
API int _mkdir(const char *);
API int _register_onexit_function(OnExit *, void (*)());
API int _rmdir(const char *);
API int _splitpath_s(const char *, char *, u64, char *, u64, char *, u64, char *, u64);
API int _stat64i32(const char *, Stat *);
API int _stricmp(const char *, const char *);
API u64 _strtoui64(const char *, char **, int);
API i64 _time64(i64 *);
API int _unlink(const char *);
API File *_wfopen(const wchar_t *, const wchar_t *);
API int _wtoi(const wchar_t *);
API double atof(const char *);
API void *bsearch(const void *, const void *, u64, u64, int (*)(const void *, const void *));
API void *calloc(u64, u64);
API __declspec(noreturn) void exit(int);
API int fclose(File *);
API int fflush(File *);
API int fgetc(File *);
API char *fgets(char *, int, File *);
API File *fopen(const char *, const char *);
API int fputs(const char *, File *);
API u64 fread(void *, u64, u64, File *);
API void free(void *);
API int fseek(File *, int, int);
API int ftell(File *);
API u64 fwrite(const void *, u64, u64, File *);
API int isalpha(int);
API void *malloc(u64);
API double pow(double, double);
API float powf(float, float);
API void qsort(void *, u64, u64, int (*)(const void *, const void *));
API void *realloc(void *, u64);
API float sinf(float);
API double sqrt(double);
API int strcat_s(char *, u64, const char *);
API u64 strftime(char *, u64, const char *, const Tm *);
API int strncpy_s(char *, u64, const char *, u64);
API double strtod(const char *, char **);
API char *strtok_s(char *, const char *, char **);
API int strtol(const char *, char **, int);
API u16 towupper(u16);
API int wcscpy_s(wchar_t *, u64, const wchar_t *);
API int wcstombs_s(u64 *, char *, u64, const wchar_t *, u64);
API int memcmp(const void *, const void *, u64);
API void *memmove(void *, const void *, u64);
API const char *strchr(const char *, int);
API const char *strstr(const char *, const char *);
API const wchar_t *wcsrchr(const wchar_t *, int);
API const char *__std_type_info_name(void *, void *);

template <class T> static bool same(const T *a, const T *b)
{
    while (*a && *a == *b) ++a, ++b;
    return *a == *b;
}
static const u64 STANDARD = 2, NARROW_IS_NARROW = 4;
static int print(char *out, u64 room, const char *format, ...)
{
    va_list rest;
    va_start(rest, format);
    const int made = __stdio_common_vsprintf(STANDARD, out, room, format, nullptr, rest);
    va_end(rest);
    return made;
}
static int print_wide(wchar_t *out, u64 room, const wchar_t *format, ...)
{
    va_list rest;
    va_start(rest, format);
    const int made = __stdio_common_vswprintf(STANDARD | NARROW_IS_NARROW, out, room, format, nullptr, rest);
    va_end(rest);
    return made;
}
static int print_part(char *out, u64 room, u64 most, const char *format, ...)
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
    const int found = __stdio_common_vsscanf(0, text, ~0ull, format, nullptr, rest);
    va_end(rest);
    return found;
}

static void formats()
{
    char text[200];
    say("whole numbers", print(text, 200, "%d %5i|%-5u|%05d %x %#X %o %+d", -1, 42, 7u, -42, 0xabcu, 0xabcu, 8, 5) == 36 && same(text, "-1    42|7    |-0042 abc 0XABC 10 +5"));
    print(text, 200, "%lld %llx %I64u %zu %hd %hhu %ld", -5000000000ll, 0x123456789abcull, 9000000000ull, 77ull, 0x18000, 0x1ff, -3);
    say("of each size", same(text, "-5000000000 123456789abc 9000000000 77 -32768 255 -3"));
    print(text, 200, "%f %.2f %8.3f|%-8.1f|%e %g %G %.0f", 1.5, 2.345, 3.14159, 2.25, 12345.678, 0.0001, 1e20, 2.5);
    say("numbers with a point", same(text, "1.500000 2.35    3.142|2.2     |1.234568e+04 0.0001 1E+20 2"));
    print(text, 200, "%s|%10s|%-6.3s|%c%%|%ls|%p|%*d", "text", "right", "cut off", 'x', L"wide", (void *)0xabc0, 4, 9);
    say("text, letters and pointers", same(text, "text|     right|cut   |x%|wide|000000000000ABC0|   9"));
    print(text, 200, "%f %f %5.1f", 1e308 * 10, -1e308 * 10, (1e308 * 10) - (1e308 * 10));
    say("numbers that are none", strstr(text, "inf -inf") == text && strstr(text, "nan"));
    say("text that does not fit", print(text, 5, "%s", "too long") == 8 && same(text, "too "));
    say("only as much as there is room for", print_part(text, 5, ~0ull, "%s", "too long") == -1 && same(text, "too "));
    wchar_t wide[60];
    say("wide formats", print_wide(wide, 60, L"%s %hs %d", L"wide", "small", 12) == 13 && same<wchar_t>(wide, L"wide small 12"));
    int a = 0, b = 0, used = 0;
    i64 large = 0;
    float f = 0;
    double d = 0;
    char word[20] = "", set[20] = "", letter = 0;
    say("sscanf", scan("12, 0x1f -5000000000 1.5 2.25e2 hello abc123 z", "%d, %x %lld %f %lf %19s %[a-c]%*d %c%n", &a, &b, &large, &f, &d, word, set, &letter, &used) == 8 &&
        a == 12 && b == 31 && large == -5000000000ll && f == 1.5f && d == 225 && same(word, "hello") && same(set, "abc") && letter == 'z' && used == 46);
    say("sscanf stops where the text differs", scan("5 x", "%d %d", &a, &b) == 1 && a == 5 && scan("", "%d", &a) == -1);
}

static int compared, order_calls;
static int by_value(const void *a, const void *b) { return ++order_calls, *(const int *)a - *(const int *)b; }
static void texts()
{
    char text[40], *next = nullptr, *end;
    say("strncpy_s and strcat_s", !strncpy_s(text, 40, "one,two;", 7) && !strcat_s(text, 40, ";three") && same(text, "one,two;three"));
    say("strtok_s", same(strtok_s(text, ",;", &next), "one") && same(strtok_s(nullptr, ",;", &next), "two") && same(strtok_s(nullptr, ",;", &next), "three") && !strtok_s(nullptr, ",;", &next));
    say("a text too long is refused", strcat_s(text, 5, "12345") == 34 && !text[0] && *_errno() == 34);
    say("numbers from text", strtol("-0x1Fz", &end, 16) == -31 && *end == 'z' && _strtoui64("18446744073709551615", nullptr, 10) == ~0ull && atof(" 1.25") == 1.25 && _wtoi(L"77x") == 77 &&
        strtod("1e3,", &end) == 1000 && *end == ',' && strtol("99999999999", nullptr, 10) == 0x7fffffff);
    say("and back", !_i64toa_s(-255, text, 40, 10) && same(text, "-255") && !_i64toa_s(-1, text, 40, 16) && same(text, "ffffffffffffffff"));
    say("letters", isalpha('g') && !isalpha('5') && towupper(L'\u00e9') == 0xc9 && !_stricmp("HeLLo", "hEllO"));
    wchar_t wide[20];
    u64 made = 0;
    say("wide text", !wcscpy_s(wide, 20, L"a/b/c") && *wcsrchr(wide, '/') == '/' && wcsrchr(wide, '/') == wide + 3 && !wcstombs_s(&made, text, 40, wide, ~0ull) && made == 6 && same(text, "a/b/c"));
    int numbers[200];
    for (int i = 0; i < 200; ++i) numbers[i] = i * 7919 % 1009;
    qsort(numbers, 200, sizeof *numbers, by_value);
    for (int i = 1; i < 200; ++i) compared += numbers[i - 1] <= numbers[i];
    const int wanted = 7919 % 1009 * 1;
    const int *found = (const int *)bsearch(&wanted, numbers, 200, sizeof *numbers, by_value);
    say("qsort and bsearch call the program", compared == 199 && order_calls > 200 && found && *found == wanted);
    say("mathematics", sqrt(2.25) == 1.5 && pow(2, 10) == 1024 && powf(3, 2) == 9 && sinf(0) == 0);
    char *block = (char *)calloc(10, 10);
    const bool clear = block && !block[0] && !block[99];
    block = (char *)realloc(block, 100000);
    void *aligned = _aligned_malloc(100, 256);
    say("memory", clear && block && !block[50] && aligned && !((u64)aligned & 255) && !((u64)malloc(1) & 15));
    memmove(block + 1, "abcdef", 6), memmove(block + 2, block + 1, 6);
    say("memmove and memcmp", !memcmp(block + 1, "aabcdef", 7) && strchr("path\\file", '\\'));
    _aligned_free(aligned), free(block);
}

static void files()
{
    _mkdir("library_test");
    File *file = fopen("library_test/a.txt", "w");
    const int printed = print_file(file, "line %d\nsecond\n", 1);
    fputs("third", file);
    fclose(file);
    file = fopen("library_test/a.txt", "rb");
    char bytes[64] = "";
    say("a text file has two characters at the end of a line", printed == 14 && fread(bytes, 1, 64, file) == 21 && same(bytes, "line 1\r\nsecond\r\nthird"));
    say("places in a file", !fseek(file, -5, 2) && ftell(file) == 16 && fgetc(file) == 't' && !fclose(file));
    file = _wfopen(L"library_test\\a.txt", L"rt");
    char line[64];
    say("reading it as text gives one", fgets(line, 64, file) && same(line, "line 1\n") && fgets(line, 64, file) && same(line, "second\n") && fgets(line, 64, file) && same(line, "third") &&
        !fgets(line, 64, file));
    fclose(file);
    Stat s = {};
    say("_stat", !_stat64i32("library_test/a.txt", &s) && s.size == 21 && (s.mode & 0xf000) == 0x8000 && s.written > 1700000000 && _stat64i32("library_test/none", &s) == -1 && *_errno() == 2);
    Found found;
    const i64 search = _findfirst64i32("library_test\\*.txt", &found);
    say("_findfirst", search != -1 && same(found.name, "a.txt") && found.size == 21 && _findnext64i32(search, &found) == -1 && !_findclose(search));
    char drive[3], folder[64], name[64], ending[16], all[260];
    say("_splitpath_s", !_splitpath_s("C:\\games\\one\\file.tar.gz", drive, 3, folder, 64, name, 64, ending, 16) && same(drive, "C:") && same(folder, "\\games\\one\\") && same(name, "file.tar") &&
        same(ending, ".gz"));
    say("_fullpath", _fullpath(all, "x\\..\\y.txt", 260) && all[1] == ':' && strstr(all, "\\y.txt") && !strstr(all, ".."));
    say("files and folders go away", !_unlink("library_test/a.txt") && !_rmdir("library_test") && !fopen("library_test/a.txt", "r"));
    const i64 then = 951782400; // 29 February 2000
    const Tm *t = _gmtime64(&then);
    say("dates", t->year == 100 && t->month == 1 && t->day == 29 && t->weekday == 2 && strftime(all, 260, "%Y-%m-%d", t) == 10 && same(all, "2000-02-29") && _time64(nullptr) > 946000000);
}

struct Animal { virtual ~Animal() {} int legs = 4; };
struct Swimmer { virtual void swim() {} int depth = 3; };
struct Duck : Animal, Swimmer { int feathers = 100; };
struct Whale : virtual Animal, virtual Swimmer { int size = 9; };
NOINLINE static void classes()
{
    Duck duck;
    Whale whale;
    Animal *volatile animal = &duck;
    Swimmer *volatile swimmer = &duck;
    Animal *volatile large = &whale;
    say("dynamic_cast down", dynamic_cast<Duck *>((Animal *)animal) == &duck && dynamic_cast<Duck *>((Swimmer *)swimmer) == &duck);
    say("and across", dynamic_cast<Swimmer *>((Animal *)animal) == (Swimmer *)swimmer && dynamic_cast<Whale *>((Animal *)animal) == nullptr);
    say("with virtual bases", dynamic_cast<Swimmer *>((Animal *)large) == &whale && dynamic_cast<Whale *>((Animal *)large) == &whale);
    say("to the whole object", dynamic_cast<void *>((Swimmer *)swimmer) == &duck);
}

static int ended;
static OnExit own_exit;
static void later() { OutputDebugStringA(++ended == 1 ? "ok      the program's exit functions run, the last one first\n" : "FAILED  the order of exit functions\n"); }
static void first() { if (++ended == 2) OutputDebugStringA("ok      and the first one last\n"); fflush(nullptr); }
static int started;
static void begin_1() { ++started; }
static void begin_2() { started *= 10; }
extern "C" void start()
{
    void (*begins[])() = {begin_1, nullptr, begin_2};
    _initterm(begins, begins + 3);
    say("_initterm", started == 10);
    say("the program's name", *__p___argc() == 1 && (*__p___argv())[0][0] && !(*__p___argv())[1]); // and none of the kit's options, such as --clock
    formats();
    texts();
    { OwnFolder folder; files(); }
    classes();
    _initialize_onexit_table(&own_exit);
    _register_onexit_function(&own_exit, begin_1);
    _execute_onexit_table(&own_exit);
    say("a table of exit functions", started == 11);
    _crt_atexit(first), _crt_atexit(later);
    fwrite("to standard output\n", 1, 19, __acrt_iob_func(1));
    exit(failures);
}
