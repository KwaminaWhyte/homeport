// The C library's functions that get a locale, printf with arguments by their number, the names with _o_, and the processors as
// Microsoft's library for parallel work asks for them.
#include "report.h"
#include <stdarg.h>

typedef long long i64;
struct Tm { int second, minute, hour, day, month, year, weekday, yearday, summer; };
struct Affinity { u64 mask; u16 group, reserved[3]; };
struct Number { u16 group; u8 number, reserved; };
API void *_create_locale(int, const char *);
API void *_wcreate_locale(int, const wchar_t *);
API void *_get_current_locale();
API void _free_locale(void *);
API int _mbtowc_l(wchar_t *, const char *, u64, void *);
API int _wctomb_l(char *, wchar_t, void *);
API double _strtod_l(const char *, char **, void *);
API double _wcstod_l(const wchar_t *, wchar_t **, void *);
API i64 _strtoi64_l(const char *, char **, int, void *);
API u64 _strtoui64_l(const char *, char **, int, void *);
API int _strcoll_l(const char *, const char *, void *);
API int _wcscoll_l(const wchar_t *, const wchar_t *, void *);
API int _stricmp_l(const char *, const char *, void *);
API u64 _strxfrm_l(char *, const char *, u64, void *);
API u64 _wcsxfrm_l(wchar_t *, const wchar_t *, u64, void *);
API int _isctype_l(int, int, void *);
API int _isalpha_l(int, void *);
API int _iswdigit_l(u16, void *);
API int _iswspace_l(u16, void *);
API int _iswpunct_l(u16, void *);
API int _tolower_l(int, void *);
API u16 _towupper_l(u16, void *);
API u64 _strftime_l(char *, u64, const char *, const Tm *, void *);
API int __stdio_common_vsprintf_p(u64, char *, u64, const char *, void *, va_list);
API int __stdio_common_vswprintf_p(u64, wchar_t *, u64, const wchar_t *, void *, va_list);
API int *_errno();
API int *__sys_nerr();
API char **__sys_errlist();
API int *__dstbias();
API void _swab(const char *, char *, int);
API int ilogbf(float);
API void _fpreset();
API int _heapchk();
API char *_gcvt(double, int, char *);
API int wmemcpy_s(wchar_t *, u64, const wchar_t *, u64);
API int _wdupenv_s(wchar_t **, u64 *, const wchar_t *);
API int _putenv_s(const char *, const char *);
API i64 _spawnl(int, const char *, const char *, ...);
API void *_popen(const char *, const char *);
API int _time32(int *);
API i64 _time64(i64 *);
API char *tmpnam(char *);
API int _sopen_dispatch(const char *, int, int, int, int *, int);
API int _locking(int, int, int);
API int _close(int);
API void *_get_osfhandle(int);
API i64 _lseeki64(int, i64, int);
API u32 GetFileType(void *);
API int WriteFile(void *, const void *, u32, u32 *, void *);
API int _unlink(const char *);
API unsigned char *_mbschr(const char *, u32);
API int _mbsicmp(const char *, const char *);
API int _o__stricmp(const char *, const char *);
API int _o_atoi(const char *);
API void *_o_malloc(u64);
API void _o_free(void *);
API u32 ___lc_codepage_func();
API u32 _o____lc_codepage_func();
API int __vcrt_InitializeCriticalSectionEx(void *, u32, u32);
API HANDLE __vcrt_GetModuleHandleW(const wchar_t *);
API HANDLE GetModuleHandleA(const char *);
API void EnterCriticalSection(void *);
API void LeaveCriticalSection(void *);
API int GetThreadGroupAffinity(HANDLE, Affinity *);
API int SetThreadGroupAffinity(HANDLE, const Affinity *, Affinity *);
API int GetProcessGroupAffinity(HANDLE, u16 *, u16 *);
API int GetNumaHighestNodeNumber(u32 *);
API void GetCurrentProcessorNumberEx(Number *);
API HANDLE GetCurrentThread();
API HANDLE GetCurrentProcess();
API u32 GetLastError();
API void *GetProcAddress(HANDLE, const char *);
API HANDLE LoadLibraryA(const char *);

template <class T> static bool same(const T *a, const T *b)
{
    while (*a && *a == *b) ++a, ++b;
    return *a == *b;
}
static int print_p(char *out, u64 room, const char *format, ...)
{
    va_list all;
    va_start(all, format);
    return __stdio_common_vsprintf_p(0, out, room, format, nullptr, all);
}
static int print_p(wchar_t *out, u64 room, const wchar_t *format, ...)
{
    va_list all;
    va_start(all, format);
    return __stdio_common_vswprintf_p(0, out, room, format, nullptr, all);
}
static void locales()
{
    void *const c = _create_locale(0, "C");
    say("the locale C, and none by a wrong name", c && _create_locale(0, "") && _wcreate_locale(0, L"C") && _get_current_locale() && !_create_locale(0, "nobody's") && !_create_locale(9, "C") &&
        !_create_locale(0, nullptr));
    struct Letters { const unsigned short *kinds; int longest; unsigned code_page; };
    const Letters *const letters = *(const Letters *const *)c; // as Microsoft's header does for isupper
    say("the kinds of letters in it", letters && letters->longest == 1 && letters->kinds['A'] & 1 && !(letters->kinds['a'] & 1) && letters->kinds['7'] & 4);
    wchar_t wide = 0;
    char one = 0, *end;
    wchar_t *wide_end;
    say("_mbtowc_l", _mbtowc_l(&wide, "\xe9x", 2, c) == 1 && wide == 0xe9 && _mbtowc_l(&wide, "", 1, c) == 0 && _mbtowc_l(&wide, "x", 0, c) == -1 && _wctomb_l(&one, 0xe9, c) == 1 && one == '\xe9');
    say("_strtod_l", _strtod_l("2.5e2;", &end, c) == 250 && *end == ';' && _wcstod_l(L"-0.5 ", &wide_end, c) == -0.5 && *wide_end == ' ');
    say("_strtoi64_l", _strtoi64_l("-9000000000z", &end, 10, c) == -9000000000 && *end == 'z' && _strtoui64_l("ffffffffffffffff", &end, 16, c) == ~0ull);
    say("_strcoll_l", _strcoll_l("a", "b", c) < 0 && _strcoll_l("b", "a", c) > 0 && !_strcoll_l("ab", "ab", c) && _wcscoll_l(L"b", L"a", c) > 0 && !_stricmp_l("AB", "ab", c));
    char out[16] = "";
    wchar_t wide_out[16] = L"";
    say("_strxfrm_l", _strxfrm_l(out, "word", 16, c) == 4 && same(out, "word") && _wcsxfrm_l(wide_out, L"words", 16, c) == 5 && same(wide_out, L"words"));
    say("the kinds of letters", _isalpha_l('a', c) && !_isalpha_l('1', c) && _isctype_l('1', 4, c) && !_isctype_l('a', 4, c) && _iswdigit_l('7', c) && _iswspace_l('\t', c) && _iswpunct_l('!', c) &&
        !_iswpunct_l('a', c));
    say("large and small letters", _tolower_l('Q', c) == 'q' && _tolower_l('1', c) == '1' && _towupper_l('q', c) == 'Q');
    const Tm day = {0, 30, 12, 29, 1, 100, 2, 59, 0};
    say("_strftime_l", _strftime_l(out, 16, "%d.%m.%Y", &day, c) == 10 && same(out, "29.02.2000"));
    _free_locale(c);
}
static void places()
{
    char out[64];
    wchar_t wide[64];
    say("printf by numbers", print_p(out, 64, "%2$s has %1$d of 100%%", 7, "Ann") == 17 && same(out, "Ann has 7 of 100%"));
    say("one argument twice", print_p(out, 64, "%1$04d %1$x", 255) == 7 && same(out, "0255 ff"));
    say("large and real ones", print_p(out, 64, "%3$.2f|%1$lld|%2$c", 1ll << 40, 'x', 0.25) == 20 && same(out, "0.25|1099511627776|x"));
    say("width and precision by number", print_p(out, 64, "%1$*2$.*3$f|", 2.0, 6, 1) == 7 && same(out, "   2.0|"));
    say("without numbers it is printf", print_p(out, 64, "%d %s", 5, "x") == 3 && same(out, "5 x"));
    say("both kinds in one are refused", print_p(out, 64, "%1$d %d", 5, 6) == -1 && *_errno() == 22);
    say("no room", print_p(out, 4, "%1$s", "long text") == -1);
    say("the length alone", print_p((char *)nullptr, 0, "%2$d%1$d", 10, 200) == 5);
    say("wide", print_p(wide, 64, L"%2$ls-%1$d", 3, L"no") == 4 && same(wide, L"no-3"));
}
static void small_ones()
{
    say("the texts of errors", *__sys_nerr() == 43 && __sys_errlist()[2] && *__sys_errlist()[2] && __sys_errlist()[43]);
    say("summer time", *__dstbias() == -3600);
    char pairs[6] = "abcde";
    _swab("abcde", pairs, 5);
    say("_swab", same(pairs, "badce"));
    _fpreset();
    say("ilogbf", ilogbf(10.0f) == 3 && ilogbf(0.25f) == -2);
    say("_heapchk", _heapchk() == -2);
    char number[32];
    say("_gcvt", same(_gcvt(3.25, 6, number), "3.25") && same(_gcvt(12, 6, number), "12."));
    wchar_t words[4] = {1, 1, 1, 1};
    say("wmemcpy_s", !wmemcpy_s(words, 4, L"abc", 4) && same(words, L"abc") && wmemcpy_s(words, 2, L"abc", 3) == 34 && !words[0] && !words[1]);
    wchar_t *value = nullptr;
    u64 size = 0;
    _putenv_s("LOCALE_TEST", "yes");
    say("_wdupenv_s", !_wdupenv_s(&value, &size, L"LOCALE_TEST") && value && same(value, L"yes") && size == 4 && !_wdupenv_s(&value, &size, L"LOCALE_NONE") && !value && !size);
    say("no other program runs", _spawnl(0, "x.exe", "x.exe", nullptr) == -1 && *_errno() == 2 && !_popen("dir", "r"));
    const i64 apart = _time64(nullptr) - _time32(nullptr);
    say("_time32", apart >= 0 && apart < 3);
    char *const name = tmpnam(nullptr);
    int file = -1;
    say("a file by a new name", name && !_sopen_dispatch(name, 0x8102 /* _O_BINARY | _O_CREAT | _O_RDWR */, 0x40, 0x180, &file, 1) && file >= 0);
    say("_locking", !_locking(file, 2, 10) && !_locking(file, 0, 10) && _locking(file, 9, 10) == -1 && *_errno() == 22);
    void *const handle = _get_osfhandle(file);
    u32 written = 0;
    say("its handle", GetFileType(handle) == 1 && _get_osfhandle(file) == handle && WriteFile(handle, "four", 4, &written, nullptr) && written == 4 && _lseeki64(file, 0, 1) == 4);
    say("and it goes away", !_close(file) && !GetFileType(handle) && !_unlink(name) && _locking(file, 2, 10) == -1 && *_errno() == 9);
    say("_mbs", _mbschr("a.b", '.')[1] == 'b' && !_mbsicmp("AB", "ab"));
}
static void second_names()
{
    say("names with _o_", !_o__stricmp("A", "a") && _o_atoi("42") == 42 && _o____lc_codepage_func() == ___lc_codepage_func());
    void *const block = _o_malloc(16);
    say("memory by them", block != nullptr);
    _o_free(block);
    say("found while running", GetProcAddress(LoadLibraryA("ucrtbase.dll"), "_o_free") && !GetProcAddress(LoadLibraryA("ucrtbase.dll"), "_o_nothing_like_it"));
    u64 section[5] = {};
    const bool made = __vcrt_InitializeCriticalSectionEx(section, 4000, 0);
    EnterCriticalSection(section), LeaveCriticalSection(section);
    say("kernel32's functions in vcruntime140", made && __vcrt_GetModuleHandleW(nullptr) == GetModuleHandleA(nullptr));
}
static void processors()
{
    Affinity all = {}, before = {}, now = {};
    say("GetThreadGroupAffinity", GetThreadGroupAffinity(GetCurrentThread(), &all) && all.mask && !all.group);
    const Affinity first = {1, 0, {}}, none = {0, 0, {}}, elsewhere = {1, 1, {}};
    say("SetThreadGroupAffinity", SetThreadGroupAffinity(GetCurrentThread(), &first, &before) && before.mask == all.mask && GetThreadGroupAffinity(GetCurrentThread(), &now) && now.mask == 1);
    say("a wrong one", !SetThreadGroupAffinity(GetCurrentThread(), &none, nullptr) && !SetThreadGroupAffinity(GetCurrentThread(), &elsewhere, nullptr) && GetLastError() == 87);
    u16 count = 0, groups[2] = {7, 7};
    say("GetProcessGroupAffinity", !GetProcessGroupAffinity(GetCurrentProcess(), &count, groups) && GetLastError() == 122 && count == 1 && GetProcessGroupAffinity(GetCurrentProcess(), &count, groups) &&
        !groups[0]);
    u32 highest = 9;
    Number number = {9, 9, 9};
    GetCurrentProcessorNumberEx(&number);
    say("one node", GetNumaHighestNodeNumber(&highest) && !highest && !number.group && !number.reserved);
}
extern "C" void start()
{
    locales();
    places();
    small_ones();
    second_names();
    processors();
    ExitProcess(failures);
}
