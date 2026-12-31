// Functions of the C library that few 64-bit programs ask for: text by letters, dates as text, a file along a list of folders, drives, and
// how the processor works with numbers that have a point.
#include "report.h"

typedef long long i64;
typedef unsigned char Byte;
struct FloatSettings { u32 control, status; };
API Byte *_mbsncpy(Byte *, const Byte *, u64), *_mbsncat(Byte *, const Byte *, u64), *_mbsnbcat(Byte *, const Byte *, u64), *_mbstok(Byte *, const Byte *), *_mbsrev(Byte *);
API u64 _mbstrlen(const char *), _mbclen(const Byte *);
API u32 _mbsnextc(const Byte *);
API int _mbbtype(Byte, int), _ismbbtrail(u32), mblen(const char *, u64), _getmbcp(), strcmp(const char *, const char *), memcmp(const void *, const void *, u64);
API char *_strdate(char *), *_strtime(char *);
API wchar_t *_wstrdate(wchar_t *), *_wstrtime(wchar_t *);
API void _searchenv(const char *, const char *, char *);
API int _putenv_s(const char *, const char *), _mkdir(const char *), _rmdir(const char *), remove(const char *), _creat(const char *, int), _write(int, const void *, u32), _close(int);
API int _chdrive(int), _getdrive();
API int fegetenv(FloatSettings *), fesetenv(const FloatSettings *), feupdateenv(const FloatSettings *), feholdexcept(FloatSettings *), fegetround(), fesetround(int), fetestexcept(int), feclearexcept(int);
API u32 _controlfp(u32, u32), _statusfp(), _clearfp();
API int _controlfp_s(u32 *, u32, u32);
API void __telemetry_main_invoke_trigger(void *), __telemetry_main_return_trigger(void *);

static const Byte *b(const char *text) { return reinterpret_cast<const Byte *>(text); }
static bool is(const Byte *text, const char *wanted) { return !strcmp(reinterpret_cast<const char *>(text), wanted); }
static int whole(double value)
{
    int out;
    __asm__ volatile("cvtsd2si %1, %0" : "=r"(out) : "x"(value));
    return out;
}
static void letters()
{
    Byte text[32];
    for (Byte &c : text) c = 'z';
    _mbsncpy(text, b("ab"), 5);
    say("_mbsncpy", !memcmp(text, "ab\0\0\0z", 6));
    say("_mbsncat and _mbsnbcat", is(_mbsncat(text, b("cdef"), 2), "abcd") && is(_mbsnbcat(text, b("ghi"), 1), "abcdg"));
    say("_mbsrev", is(_mbsrev(text), "gdcba"));
    Byte words[] = " one,two ";
    Byte *first = _mbstok(words, b(" ,")), *second = _mbstok(nullptr, b(" ,"));
    say("_mbstok", is(first, "one") && is(second, "two") && !_mbstok(nullptr, b(" ,")));
    say("letters of one byte", _mbstrlen("four") == 4 && _mbclen(b("a")) == 1 && _mbsnextc(b("\xe4" "b")) == 0xe4 && !_mbbtype(0xe4, 0) && !_ismbbtrail(0x41) && mblen("x", 1) == 1 && !mblen("", 1) && !_getmbcp());
}
static bool digits(const char *text, char between)
{
    for (int i = 0; i < 8; ++i) if (i % 3 == 2 ? text[i] != between : text[i] < '0' || text[i] > '9') return false;
    return !text[8];
}
static void places()
{
    char date[9], time[9];
    wchar_t wide[9], wide_time[9];
    say("_strdate and _strtime", _strdate(date) == date && digits(date, '/') && _strtime(time) == time && digits(time, ':'));
    _wstrdate(wide), _wstrtime(wide_time);
    say("in wide letters", wide[0] == date[0] && wide[2] == '/' && wide[7] == date[7] && !wide[8] && wide_time[2] == ':' && !wide_time[8]);
    char found[260] = "x";
    _mkdir("seldom");
    const int file = _creat("seldom\\here.txt", 0600);
    say("_creat", file >= 0 && _write(file, "1", 1) == 1 && !_close(file));
    _putenv_s("SELDOM", ";no such folder;seldom\\");
    _searchenv("here.txt", "SELDOM", found);
    say("_searchenv", !strcmp(found, "seldom\\here.txt"));
    _searchenv("not here.txt", "SELDOM", found);
    say("_searchenv finds nothing", !*found);
    remove("seldom\\here.txt"), _rmdir("seldom");
    say("_chdrive", _getdrive() == 3 && !_chdrive(3) && _chdrive(20) == -1);
}
static void numbers()
{
    enum { NEAR = 0, DOWN = 0x100, UP = 0x200, CUT = 0x300 };
    FloatSettings before, held;
    say("fegetenv", !fegetenv(&before) && (before.control & 0x31f) == 0x1f && fegetround() == NEAR && whole(2.5) == 2);
    say("fesetround", !fesetround(UP) && fegetround() == UP && whole(2.1) == 3 && !fesetround(DOWN) && whole(-2.1) == -3 && !fesetround(CUT) && whole(2.9) == 2 && fesetround(5) && fegetround() == CUT);
    say("_controlfp tells the same", (_controlfp(0, 0) & 0x300) == CUT && (_controlfp(UP, 0x300) & 0x300) == UP && fegetround() == UP);
    say("fesetenv", !fesetenv(&before) && fegetround() == NEAR && whole(2.1) == 2);
    volatile double one = 1, none = 0, huge = 1e300, out;
    feclearexcept(0x1f);
    say("nothing has happened", !fetestexcept(0x1f) && !(_statusfp() & 0x1f));
    out = one / none;
    say("divided by zero", fetestexcept(8) == 8 && !fetestexcept(0x10) && (_statusfp() & 8));
    out = none / none; // each result is looked at: a calculation that nobody reads is left out when the converted program is compiled
    say("invalid", out != out && fetestexcept(0x10) == 0x10);
    out = huge * huge;
    say("too large", out > huge && fetestexcept(0x14) == 0x14);
    feclearexcept(8);
    say("one of them is forgotten", !fetestexcept(8) && fetestexcept(0x10) == 0x10);
    say("feholdexcept", !feholdexcept(&held) && (held.status & 0x14) == 0x14 && !fetestexcept(0x1f));
    out = one / none;
    say("_clearfp", (_clearfp() & 8) && !(_statusfp() & 8));
    u32 now = 0;
    say("_controlfp_s", !_controlfp_s(&now, CUT, 0x300) && (now & 0x300) == CUT && whole(3.9) == 3);
    fesetenv(&before);
}
extern "C" void start()
{
    __telemetry_main_invoke_trigger(nullptr), __telemetry_main_return_trigger(nullptr);
    letters(), places(), numbers();
    ExitProcess(failures);
}
