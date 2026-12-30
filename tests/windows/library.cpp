// The functions and variables of Microsoft's C library that 32-bit programs import from msvcrt.dll.
#include "report.h"
#include <stdarg.h>

typedef long long i64;
typedef unsigned long long u64;
typedef unsigned short u16;
struct File { char *next; int left; char *base; int flags, number, letter, size; char *name; }; // struct _iobuf
struct Tm { int second, minute, hour, day, month, year, weekday, yearday, summer; };
struct Stat { u32 drive; u16 number, mode; short links, user, group; u32 device; int size, read, written, made; };
struct Found { u32 attributes; int made, read, written, size; char name[260]; };
struct Div { int quotient, rest; };
API File _iob[];
API int _adjust_fdiv, __mb_cur_max, _fmode;
API char *_acmdln;
API const u16 *_pctype;
API double _HUGE;
API u32 _winmajor, _winver;
API char **_environ;
API double sin(double), cos(double), sqrt(double), pow(double, double), floor(double), fabs(double), ldexp(double, int), modf(double, double *), frexp(double, int *), _hypot(double, double), atof(const char *),
    strtod(const char *, char **), fmod(double, double), ceil(double), log(double), exp(double), acos(double), atan(double);
API int _finite(double), _isnan(double), _fpclass(double);
API u32 _controlfp(u32, u32), _clearfp(), _statusfp();
API int sprintf(char *, const char *, ...), _snprintf(char *, u32, const char *, ...), swprintf(wchar_t *, const wchar_t *, ...), _vsnprintf(char *, u32, const char *, va_list), sscanf(const char *, const char *, ...);
API u32 strlen(const char *), strspn(const char *, const char *), wcslen(const wchar_t *);
API char *strcpy(char *, const char *), *strcat(char *, const char *), *strncpy(char *, const char *, u32), *_strrev(char *), *_strlwr(char *), *_strdup(const char *), *_itoa(int, char *, int), *_ultoa(u32, char *, int),
    *_i64toa(i64, char *, int), *_ltoa(int, char *, int), *setlocale(int, const char *), *strtok(char *, const char *), *getenv(const char *), *strerror(int);
API const char *strstr(const char *, const char *), *strrchr(const char *, int);
API int strcmp(const char *, const char *), strncmp(const char *, const char *, u32), _stricmp(const char *, const char *), _strnicmp(const char *, const char *, u32), memcmp(const void *, const void *, u32),
    atoi(const char *), _wtoi(const wchar_t *), toupper(int), isspace(int), isdigit(int), _wcsicmp(const wchar_t *, const wchar_t *), abs(int), _putenv(const char *);
API u32 wcstoul(const wchar_t *, wchar_t **, int), wcstombs(char *, const wchar_t *, u32);
API i64 _atoi64(const char *), _lseeki64(int, i64, int);
API Div div(int, int);
API void *memmove(void *, const void *, u32), *malloc(u32), *calloc(u32, u32), *realloc(void *, u32);
API const void *memchr(const void *, int, u32), *bsearch(const void *, const void *, u32, u32, int (*)(const void *, const void *));
API void free(void *), qsort(void *, u32, u32, int (*)(const void *, const void *)), srand(u32);
API u32 _msize(void *);
API int rand(), *_errno();
API File *fopen(const char *, const char *), *_wfopen(const wchar_t *, const wchar_t *);
API int fclose(File *), fprintf(File *, const char *, ...), fseek(File *, int, int), fflush(File *), _filbuf(File *), _flsbuf(int, File *), fscanf(File *, const char *, ...), _fileno(File *), ftell(File *),
    ferror(File *), vfprintf(File *, const char *, va_list), printf(const char *, ...);
API void *_get_osfhandle(int);
extern "C" __declspec(dllimport) u32 __stdcall GetFileType(void *);
extern "C" __declspec(dllimport) int __stdcall ReadFile(void *, void *, u32, u32 *, void *);
API void clearerr(File *), _lock(int), _unlock(int);
API char *fgets(char *, int, File *), *_strdate(char *), *_fullpath(char *, const char *, u32), *ctime(const int *), *tmpnam(char *);
API u32 fread(void *, u32, u32, File *), fwrite(const void *, u32, u32, File *), strftime(char *, u32, const char *, const Tm *);
API int _stat(const char *, Stat *), _mkdir(const char *), _rmdir(const char *), _unlink(const char *), _findfirst(const char *, Found *), _findnext(int, Found *), _findclose(int), _open(const char *, int, ...), _close(int),
    _read(int, void *, u32), _access(const char *, int);
API void _splitpath(const char *, char *, char *, char *, char *);
API int time(int *), mktime(Tm *);
API Tm *gmtime(const int *), *localtime(const int *);
API u32 _beginthreadex(void *, u32, u32(__stdcall *)(void *), void *, u32, u32 *);
API void _endthreadex(u32);
typedef int (*Function)();
API Function _onexit(Function), __dllonexit(Function, Function **, Function **);
API void _initterm(Function *, Function *);
API int __getmainargs(int *, char ***, char ***, int, int *);
API __declspec(noreturn) void exit(int);
API void (*signal(int, void (*)(int)))(int);
API int raise(int);
extern "C" void _CIsin(), _CIpow(), _ftol();
extern "C" int _fltused = 0;
void operator delete(void *block, u32) noexcept { operator delete(block); }
#pragma function(memset, memcpy, memmove, memcmp, memchr, strlen, strcmp, strncmp, strcpy, strncpy, strcat, strstr, strrchr, strspn, wcslen, abs, isdigit, toupper)

extern "C" void *memset(void *to, int value, u32 n) { for (u32 i = 0; i < n; ++i) ((volatile char *)to)[i] = (char)value; return to; }
extern "C" void *memcpy(void *to, const void *from, u32 n) { for (u32 i = 0; i < n; ++i) ((volatile char *)to)[i] = ((const char *)from)[i]; return to; }

static bool same(const char *a, const char *b) { return !strcmp(a, b); }
static int print_list(char *out, u32 room, const char *format, ...)
{
    va_list rest;
    va_start(rest, format);
    const int made = _vsnprintf(out, room, format, rest);
    va_end(rest);
    return made;
}

static int print_file(File *file, const char *format, ...)
{
    va_list rest;
    va_start(rest, format);
    const int made = vfprintf(file, format, rest);
    va_end(rest);
    return made;
}

static void formats()
{
    char text[200];
    wchar_t wide[50];
    say("whole numbers", sprintf(text, "%d|%5d|%-5d|%05d|%x|%#X|%+d|%u", -7, 42, 42, 42, 255, 255, 3, 4000000000u) == 42 && same(text, "-7|   42|42   |00042|ff|0XFF|+3|4000000000"));
    say("of 64 bits", sprintf(text, "%I64d %s %I64x", -5000000000ll, "next", 0x123456789abcull) && same(text, "-5000000000 next 123456789abc"));
    say("numbers with a point", sprintf(text, "%.2f|%g|%e|%8.3f|%s", 3.14159, 0.0001, 12345.678, -2.5, "x") && same(text, "3.14|0.0001|1.234568e+004|  -2.500|x"));
    say("no number, and too large", sprintf(text, "%f|%g|%.2f|%8.1f|%f", _HUGE, -_HUGE, _HUGE, _HUGE, _HUGE - _HUGE) && same(text, "1.#INF00|-1.#INF|1.#J|     1.$|-1.#IND00"));
    say("addresses", sprintf(text, "%p", (void *)0xabc12) == 8 && same(text, "000ABC12"));
    say("text in formats", sprintf(text, "%.3s|%5s|%c|%S|%%|%s", "abcdef", "ab", 'z', L"wide", (char *)nullptr) && same(text, "abc|   ab|z|wide|%|(null)"));
    text[3] = '!', text[4] = 0;
    say("_snprintf without room for the end", _snprintf(text, 3, "%s", "abc") == 3 && same(text, "abc!") && _snprintf(text, 3, "abcd") == -1);
    say("_vsnprintf", print_list(text, 200, "%d-%s-%.1f", 1, "two", 3.0) == 9 && same(text, "1-two-3.0"));
    say("swprintf", swprintf(wide, L"%s %d %hs", L"wide", 5, "narrow") == 13 && !_wcsicmp(wide, L"WIDE 5 Narrow"));
    int a = 0, b = 0, read = 0;
    float f = 0;
    double d = 0;
    i64 large = 0;
    char word[20] = "", letter = 0;
    say("sscanf", sscanf("12 0x1f 2.5 -1e3 name:7 9000000000", "%d %x %f %lf %[a-z]%c%*d%n %I64d", &a, &b, &f, &d, word, &letter, &read, &large) == 7 && a == 12 && b == 31 && f == 2.5f && d == -1000 &&
        same(word, "name") && letter == ':' && read == 23 && large == 9000000000ll);
}
static void texts()
{
    char text[100] = "One";
    strcat(strcpy(text, "Hello"), ", you");
    say("copies", same(text, "Hello, you") && strlen(text) == 10 && same(strncpy(text, "abc", 6), "abc") && !text[5]);
    say("comparing", strcmp("a", "b") < 0 && strncmp("abc", "abd", 2) == 0 && !_stricmp("HeLLo", "hEllO") && _strnicmp("abX", "ABy", 3) < 0 && strcmp("\xe9", "z") > 0);
    say("finding", same(strstr("needle in hay", "in"), "in hay") && same(strrchr("a\\b\\c", '\\'), "\\c") && strspn("aabbc", "ab") == 4 && memchr("abc", 'c', 3) && !memchr("abc", 'd', 3));
    strcpy(text, "x, y;z");
    const char *one = strtok(text, ", "), *two = strtok(nullptr, ";"), *three = strtok(nullptr, ";");
    say("strtok", same(one, "x") && same(two, " y") && same(three, "z") && !strtok(nullptr, ";"));
    char *own = _strdup("Copy");
    say("_strdup, _strrev and _strlwr", same(_strlwr(_strrev(own)), "ypoc"));
    free(own);
    char *end;
    say("numbers from text", atoi(" -12x") == -12 && _wtoi(L"77") == 77 && wcstoul(L"0xff", nullptr, 0) == 255 && _atoi64("-9000000000") == -9000000000ll && atof("1.5e2") == 150 && strtod("2.5z", &end) == 2.5 && *end == 'z');
    char a[40], b[40], c[40];
    say("text from numbers", same(_itoa(-255, a, 10), "-255") && same(_ultoa(4000000000u, b, 16), "ee6b2800") && same(_i64toa(-9000000000ll, c, 10), "-9000000000") && same(_ltoa(-1, a, 16), "ffffffff"));
    say("kinds of letters", isspace('\t') && isdigit('5') && !isdigit('a') && toupper('q') == 'Q' && _pctype['A'] & 1 && _pctype['7'] & 4 && !(_pctype['7'] & 1) && !_pctype[-1]);
    say("wide text", wcslen(L"four") == 4 && wcstombs(text, L"wide", 100) == 4 && same(text, "wide") && __mb_cur_max == 1);
    say("setlocale", same(setlocale(0, nullptr), "C") && !setlocale(0, "nowhere") && same(strerror(2), "No such file or directory"));
}

static int by_first(const void *a, const void *b) { return *(const char *)a - *(const char *)b; }
static int by_number(const void *a, const void *b) { return *(const int *)a - *(const int *)b; }
static double through_stack(void (*function)(), double first, double second)
{
    double out;
    __asm {
        fld first
        fld second
        call function
        fstp out
    }
    return out;
}
static double sine_on_stack(double value)
{
    __asm {
        fld value
        call _CIsin
        fstp value
    }
    return value;
}
static i64 whole(double value, double below, double *left) // _ftol takes only its own number off the stack
{
    u32 low, high;
    __asm {
        fld below
        fld value
        call _ftol
        mov low, eax
        mov high, edx
        mov ecx, left
        fstp qword ptr [ecx]
    }
    return (i64)((u64)high << 32 | low);
}
static u32 rounded(double value)
{
    u32 out;
    __asm {
        fld value
        fistp out
    }
    return out;
}
static void numbers()
{
    double part, left = 0;
    // Volatile, so that the compiler does not work the answers out itself.
    double (*volatile sine)(double) = sin, (*volatile cosine)(double) = cos, (*volatile root)(double) = sqrt, (*volatile lower)(double) = floor, (*volatile size_of)(double) = fabs;
    double (*volatile upper)(double) = ceil, (*volatile logarithm)(double) = log, (*volatile raised)(double) = exp, (*volatile arc)(double) = acos, (*volatile slope)(double) = atan;
    double (*volatile power_of)(double, double) = pow, (*volatile rest_of)(double, double) = fmod, (*volatile scaled)(double, int) = ldexp;
    int power;
    say("mathematics", sine(0.0) == 0 && cosine(0.0) == 1 && root(81.0) == 9 && power_of(2.0, 10.0) == 1024 && lower(-1.5) == -2 && size_of(-3.5) == 3.5 && scaled(3.0, 4) == 48 && _hypot(3.0, 4.0) == 5 && rest_of(7.5, 2.0) == 1.5);
    say("numbers in parts", modf(-3.75, &part) == -0.75 && part == -3 && frexp(40.0, &power) == 0.625 && power == 6 && abs(-9) == 9);
    say("and more", upper(1.2) == 2 && logarithm(1.0) == 0 && raised(0.0) == 1 && arc(1.0) == 0 && slope(1.0) * 4 > 3.14159265 && slope(1.0) * 4 < 3.14159266);
    const Div d = div(-17, 5);
    say("div", d.quotient == -3 && d.rest == -2);
    say("special numbers", !_finite(_HUGE) && _finite(1.0) && _isnan(_HUGE - _HUGE) && _fpclass(-_HUGE) == 4 && _fpclass(1.0) == 0x100);
    say("functions with numbers on the stack", sine_on_stack(0.0) == 0 && through_stack(_CIpow, 2.0, 8.0) == 256);
    say("_ftol", whole(-2.9, 7.0, &left) == -2 && left == 7 && whole(9000000000.5, 1.0, &left) == 9000000000ll);
    say("_controlfp tells", (_controlfp(0, 0) & 0x300) == 0 && (_controlfp(0, 0) & 0x30000) == 0x10000);
    const u32 even = rounded(2.5);
    _controlfp(0x200, 0x300);
    const u32 up = rounded(2.1);
    _controlfp(0x300, 0x300);
    const u32 cut = rounded(2.9);
    _controlfp(0, 0x300);
    say("and sets how numbers are rounded", even == 2 && up == 3 && cut == 2 && rounded(2.9) == 3);
    srand(1);
    const int first = rand(), second = rand();
    say("rand", first == 41 && second == 18467);
}
static void memory()
{
    auto *block = (char *)calloc(10, 5);
    say("calloc is clear", !block[0] && !block[49] && _msize(block) >= 50);
    block = (char *)realloc(strcpy(block, "kept"), 5000);
    auto *fresh = (char *)realloc(nullptr, 300);
    say("realloc of nothing is malloc", fresh && _msize(fresh) >= 300 && same(strcpy(fresh, "new"), "new"));
    free(fresh);
    say("realloc keeps", same(block, "kept") && !realloc(block, 0));
    char text[] = "abcdef";
    memmove(text + 1, text, 4);
    say("memmove and memcmp", same(text, "aabcdf") && memcmp("abc", "abd", 3) < 0);
    char names[][3] = {"b1", "a1", "b2", "a2", "a3"};
    qsort(names, 5, 3, by_first);
    say("qsort", same(names[0], "a1") && same(names[1], "a2") && same(names[2], "a3") && same(names[3], "b1") && same(names[4], "b2"));
    const int sorted[] = {1, 4, 9, 16, 25}, wanted = 16, none = 17;
    say("bsearch", bsearch(&wanted, sorted, 5, 4, by_number) == sorted + 3 && !bsearch(&none, sorted, 5, 4, by_number));
}

static int get(File *f) { return --f->left >= 0 ? (u32)(unsigned char)*f->next++ : _filbuf(f); } // the macro getc of the old stdio.h
static int put(int c, File *f) { return --f->left >= 0 ? (u32)(unsigned char)(*f->next++ = (char)c) : _flsbuf(c, f); }
static void files()
{
    _mkdir("crt_test");
    File *file = fopen("crt_test\\a.txt", "w");
    const int printed = fprintf(file, "line %d\n%s\n", 1, "second");
    put('t', file), print_file(file, "%s %d", "hird", 5);
    fclose(file);
    file = fopen("crt_test/a.txt", "rb");
    char bytes[64] = "";
    say("a text file has two characters at the end of a line", printed == 14 && fread(bytes, 1, 64, file) == 23 && same(bytes, "line 1\r\nsecond\r\nthird 5"));
    const bool ended = file->flags & 0x10;
    clearerr(file);
    say("clearerr", ended && !(file->flags & 0x10) && !ferror(file) && fread(bytes + 40, 1, 1, file) == 0);
    say("the macros of FILE", file->flags & 0x10 && !(file->flags & 0x20) && !fseek(file, 0, 0) && !(file->flags & 0x10) && get(file) == 'l' && get(file) == 'i' && ftell(file) == 2 && _fileno(file) == file->number);
    fclose(file);
    file = _wfopen(L"crt_test\\a.txt", L"r");
    char line[64], word[20] = "";
    int number = 0;
    say("reading it as text gives one", fgets(line, 64, file) && same(line, "line 1\n") && fgets(line, 64, file) && same(line, "second\n") && fscanf(file, "%s %d", word, &number) == 2 && same(word, "third") && number == 5 &&
        !fgets(line, 64, file));
    fclose(file);
    Stat s = {};
    say("_stat", !_stat("crt_test/a.txt", &s) && s.size == 23 && (s.mode & 0xf000) == 0x8000 && s.written > 1700000000 && _stat("crt_test/none", &s) == -1 && *_errno() == 2);
    Found found;
    const int search = _findfirst("crt_test\\*.txt", &found);
    say("_findfirst", search != -1 && same(found.name, "a.txt") && found.size == 23 && _findnext(search, &found) == -1 && !_findclose(search));
    const int by_number = _open("crt_test/a.txt", 0x8000);
    say("files by number", by_number > 2 && _lseeki64(by_number, -7, 2) == 16 && _read(by_number, bytes, 5) == 5 && !strncmp(bytes, "third", 5) && !_close(by_number) && _close(by_number) == -1 && *_errno() == 9);
    const int handled = _open("crt_test/a.txt", 0x8000);
    void *const handle = _get_osfhandle(handled);
    u32 done = 0;
    say("the handle of one is at the same place", GetFileType(handle) == 1 && _get_osfhandle(handled) == handle && _lseeki64(handled, -7, 2) == 16 && ReadFile(handle, bytes, 5, &done, nullptr) && done == 5
        && !strncmp(bytes, "third", 5) && _lseeki64(handled, 0, 1) == 21);
    say("and ends with it", !_close(handled) && !GetFileType(handle) && _get_osfhandle(handled) == reinterpret_cast<void *>(-1) && *_errno() == 9);
    char drive[3], folder[64], name[64], ending[16], all[260];
    _splitpath("C:\\games\\one\\file.tar.gz", drive, folder, name, ending);
    say("_splitpath", same(drive, "C:") && same(folder, "\\games\\one\\") && same(name, "file.tar") && same(ending, ".gz"));
    say("_fullpath", _fullpath(all, "x\\..\\y.txt", 260) && all[1] == ':' && strstr(all, "\\y.txt") && !strstr(all, ".."));
    say("files and folders go away", !_unlink("crt_test/a.txt") && _access("crt_test/a.txt", 0) == -1 && !_rmdir("crt_test") && !fopen("crt_test/a.txt", "r"));
    say("a file that is not open", ferror(&_iob[1]) == 0 && fclose(&_iob[10]) == -1 && !(_iob[1].flags & 0x20) && _iob[2].number == 2);
    const int then = 951782400; // 29 February 2000
    Tm t = *gmtime(&then);
    say("dates", t.year == 100 && t.month == 1 && t.day == 29 && t.weekday == 2 && strftime(all, 260, "%Y-%m-%d", &t) == 10 && same(all, "2000-02-29") && time(nullptr) > 946000000);
    Tm local = *localtime(&then);
    say("mktime", mktime(&local) == then && strlen(ctime(&then)) == 25 && strlen(_strdate(all)) == 8 && all[2] == '/' && all[5] == '/');
}

static int in_thread;
static u32 __stdcall thread(void *)
{
    in_thread = *_errno();
    *_errno() = 33;
    _endthreadex(12);
    return 0;
}
static int signalled;
static void on_signal(int number) { signalled = number; }
static void around()
{
    *_errno() = 5;
    u32 id = 0, code = 0;
    const auto handle = (HANDLE)_beginthreadex(nullptr, 0, thread, nullptr, 0, &id);
    WaitForSingleObject(handle, FOREVER);
    GetExitCodeThread(handle, &code);
    CloseHandle(handle);
    say("each thread has its own errno", *_errno() == 5 && !in_thread && code == 12 && id);
    int count = 0, how = 0;
    char **words, **variables;
    __getmainargs(&count, &words, &variables, 0, &how);
    say("the command line", count >= 1 && words[0][0] && !words[count] && variables[0] && _acmdln[0]);
    _putenv("OWN_VARIABLE=here");
    say("the environment", same(getenv("OWN_VARIABLE"), "here") && !getenv("NO_VARIABLE") && !_putenv("OWN_VARIABLE=") && !getenv("OWN_VARIABLE") && _environ[0]);
    say("the version", _winmajor >= 5 && _winver >> 8 == _winmajor && !_adjust_fdiv && !_fmode);
    _lock(5), _unlock(5);
    signal(15, on_signal);
    say("signals", !raise(15) && signalled == 15 && signal(15, on_signal) == nullptr);
    auto *number = new int(5);
    say("new and delete", *number == 5);
    delete number;
}

static int ended;
static int later() { return OutputDebugStringA(++ended == 1 ? "ok      the program's exit functions run, the last one first\n" : "FAILED  the order of exit functions\n"), 0; }
static int first() { return OutputDebugStringA(++ended == 2 ? "ok      and the first one last\n" : "FAILED  the first one last\n"), 0; }
static int called;
static int count_call() { return ++called; }
extern "C" void start()
{
    formats();
    texts();
    numbers();
    memory();
    files();
    around();
    auto *begin = (Function *)malloc(8), *end = begin; // as the start-up code of a DLL has it
    for (int i = 0; i < 100; ++i) __dllonexit(count_call, &begin, &end);
    _initterm(begin, end);
    say("a DLL's own table of exit functions", end - begin == 100 && called == 100);
    _onexit(first), _onexit(later);
    say("printf", printf("%s %d\n", "printed", 1) == 10);
    fwrite("to standard output\n", 1, 19, &_iob[1]);
    exit(failures);
}
