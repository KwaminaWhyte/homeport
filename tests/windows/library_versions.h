// What only msvcr71 to msvcr120 and the vcruntime140 after them have, for programs of both sizes. Each library is asked by its own name.
#include <stdarg.h>

typedef decltype(sizeof 0) Size;
#define IMPORTED __declspec(dllimport)
struct Raised { u32 code, flags; Raised *next; void *address; u32 count; Size info[15]; };
struct Context;
struct _EXCEPTION_POINTERS { Raised *record; Context *context; };
struct __type_info_node;
class type_info { // the program asks the library for the name, and keeps the list
public:
    IMPORTED const char *name(__type_info_node *) const;
    IMPORTED bool operator==(const type_info &) const;
    IMPORTED bool before(const type_info &) const;
};
namespace std {
class IMPORTED exception {
public:
    exception(), exception(const char *const &), exception(const char *const &, int), exception(const exception &);
    exception &operator=(const exception &);
    virtual ~exception();
    virtual const char *what() const;
private:
    const char *text;
    int owned;
};
class IMPORTED bad_cast : public exception { public: bad_cast(const char *), bad_cast(const bad_cast &); virtual ~bad_cast(); };
class IMPORTED bad_typeid : public exception { public: bad_typeid(const char *), bad_typeid(const bad_typeid &); virtual ~bad_typeid(); };
}
typedef void (__cdecl *Plain)();
typedef void (__cdecl *Translator)(unsigned, _EXCEPTION_POINTERS *);
IMPORTED Plain set_unexpected(Plain);
IMPORTED void unexpected();
IMPORTED Translator _set_se_translator(Translator);
API Raised **__current_exception();
API Context **__current_exception_context();
API int __vcrt_InitializeCriticalSectionEx(void *, u32, u32);
API void __stdcall RaiseException(u32, u32, u32, const Size *);

API void *_encode_pointer(void *), *_decode_pointer(void *), *_encoded_null(), *_malloc_crt(Size);
API void _crt_debugger_hook(int), free(void *);
API int __CppXcptFilter(unsigned, void *), _set_SSE2_enable(int), _getmaxstdio(), _get_pgmptr(char **);
API unsigned short __crtGetShowWindowMode();
extern "C" IMPORTED char *_pgmptr;
extern "C" IMPORTED int __argc;
API int _vswprintf_c_l(wchar_t *, Size, const wchar_t *, void *, va_list), _snprintf_l(char *, Size, const char *, void *, ...), _sprintf_s_l(char *, Size, const char *, void *, ...),
    _sscanf_l(const char *, const char *, void *, ...), _scwprintf_l(const wchar_t *, void *, ...), _swprintf_c(wchar_t *, Size, const wchar_t *, ...);
API int _wcsset_s(wchar_t *, Size, wchar_t), _strnset_s(char *, Size, int, Size), _ecvt_s(char *, Size, double, int, int *, int *), _gcvt_s(char *, Size, double, int),
    _wputenv_s(const wchar_t *, const wchar_t *), _wgetenv_s(Size *, wchar_t *, Size, const wchar_t *), _dupenv_s(char **, Size *, const char *), _atoi_l(const char *, void *),
    _strerror_s(char *, Size, const char *), _set_errno(int);
API wchar_t *_wcserror(int), *_wgetdcwd(int, wchar_t *, int);
API char *_strnset(char *, int, Size);
API double difftime(Size, Size);

template <class T> static bool same(const T *a, const T *b) { while (*a && *a == *b) ++a, ++b; return *a == *b; }
static int print_wide(wchar_t *out, Size room, const wchar_t *format, ...)
{
    va_list rest;
    va_start(rest, format);
    const int made = _vswprintf_c_l(out, room, format, nullptr, rest);
    va_end(rest);
    return made;
}

static void texts()
{
    wchar_t wide[40], folder[260];
    char text[80], *copy = nullptr;
    int point = 0, below = 0, a = 0, b = 0;
    Size needed = 0;
    say("_vswprintf_c_l", print_wide(wide, 40, L"%s %d %S", L"one", 2, "three") == 11 && same(wide, L"one 2 three"));
    say("_swprintf_c", _swprintf_c(wide, 40, L"%05d", 42) == 5 && same(wide, L"00042") && _swprintf_c(wide, 3, L"%05d", 42) < 0);
    say("_snprintf_l, and three digits of the exponent", _snprintf_l(text, 80, "%g|%.1f", nullptr, 1e20, 2.5) == 10 && same(text, "1e+020|2.5"));
    say("_sprintf_s_l", _sprintf_s_l(text, 80, "%s-%c", nullptr, "ab", 'c') == 4 && same(text, "ab-c"));
    say("_scwprintf_l", _scwprintf_l(L"%d%d", nullptr, 123, 45) == 5);
    say("_sscanf_l", _sscanf_l("12 -7", "%d %d", nullptr, &a, &b) == 2 && a == 12 && b == -7);
    say("_atoi_l", _atoi_l("321", nullptr) == 321);
    wide[0] = 'a', wide[1] = 'b', wide[2] = 0;
    say("_wcsset_s", !_wcsset_s(wide, 40, L'x') && same(wide, L"xx"));
    say("_strnset", same(_strnset(text, '*', 2), "**-c") && !_strnset_s(text, 80, '#', 3) && same(text, "###c"));
    say("_ecvt_s", !_ecvt_s(text, 80, -12.345, 4, &point, &below) && same(text, "1235") && point == 2 && below);
    say("_gcvt_s", !_gcvt_s(text, 80, 0.5, 5) && same(text, "0.5") && _gcvt_s(text, 2, 1234.5, 6));
    say("_wcserror", same(_wcserror(2), L"No such file or directory"));
    _set_errno(2);
    say("_strerror_s", !_strerror_s(text, 80, "here") && same(text, "here: No such file or directory\n"));
    say("_wputenv_s and _wgetenv_s", !_wputenv_s(L"KIT_TEST", L"value") && !_wgetenv_s(&needed, wide, 40, L"KIT_TEST") && needed == 6 && same(wide, L"value")
        && _wgetenv_s(&needed, wide, 3, L"KIT_TEST") == 34 && needed == 6);
    say("_dupenv_s", !_dupenv_s(&copy, &needed, "KIT_TEST") && needed == 6 && same(copy, "value"));
    free(copy);
    say("_dupenv_s without one", !_dupenv_s(&copy, &needed, "KIT_TEST_NONE") && !needed && !copy);
    say("_wgetdcwd", _wgetdcwd(0, folder, 260) == folder && folder[1] == ':');
    say("difftime", difftime(1000, 400) == 600);
}

struct Base { virtual ~Base() {} };
struct One : Base { int one = 1; };
struct Two : Base { int two = 2; };
struct Own : std::exception { int more; Own(const char *text) : std::exception(text), more(5) {} };
NOINLINE static int cast_to(Base *base) { return dynamic_cast<Two &>(*base).two; }
NOINLINE static void throw_kind(int kind)
{
    const char *text = "a text";
    if (kind == 1) throw std::exception(text);
    if (kind == 2) throw Own("own");
    if (kind == 3) throw std::bad_cast("made here");
}
NOINLINE static bool caught(int kind, const char *expected)
{
    try { throw_kind(kind); } catch (const std::exception &e) { return same(e.what(), expected); }
    return false;
}
static void classes()
{
    say("std::exception", caught(1, "a text"));
    say("a class of the program that comes from it", caught(2, "own"));
    say("std::bad_cast as its base", caught(3, "made here"));
    const char *text = "kept";
    std::exception kept(text, 1), copied(kept), empty, assigned(text);
    say("the text that stays the caller's", kept.what() == text && copied.what() == text && assigned.what() != text);
    assigned = empty;
    say("the text without one", same(assigned.what(), "Unknown exception"));
    One one;
    Two two;
    int bad = 0;
    try { bad = cast_to(&one); } catch (const std::bad_cast &e) { bad = same(e.what(), "Bad dynamic_cast!") ? 10 : 20; }
    say("a cast that fails throws std::bad_cast", bad == 10 && cast_to(&two) == 2);
    try { bad = cast_to(&one); } catch (const std::exception &e) { bad = same(typeid(e).name(nullptr), "class std::bad_cast") ? 30 : 40; }
    say("which is a std::exception, and knows its type", bad == 30);
    Base *base = &one, *none = nullptr;
    say("typeid", typeid(*base) == typeid(One) && !(typeid(*base) == typeid(Two)) && same(typeid(*base).name(nullptr), "struct One") && typeid(One).before(typeid(Two)));
    try { bad = typeid(*none) == typeid(One); } catch (const std::bad_typeid &) { bad = 50; }
    say("typeid of nothing", bad == 50);
}

struct Fault { unsigned code; };
static void __cdecl translate(unsigned code, _EXCEPTION_POINTERS *pointers) { if (code == 0xc0000094 && pointers->record->code == code && pointers->context) throw Fault{code}; }
static void other_error() { throw 9; }
NOINLINE static int raise(u32 code)
{
    try { RaiseException(code, 0, 0, nullptr); } catch (const Fault &f) { return f.code == code; } catch (int) { return 5; }
    return 3; // somebody let it go on
}
static void handlers()
{
    say("_set_se_translator", !_set_se_translator(translate) && raise(0xc0000094) == 1 && _set_se_translator(nullptr) == translate);
    int got = 0;
    say("set_unexpected", !set_unexpected(other_error));
    try { unexpected(); } catch (int v) { got = v; }
    say("what the handler throws comes out of unexpected", got == 9 && set_unexpected(nullptr) == other_error);
    say("no exception is caught now", !*__current_exception() && !*__current_exception_context());
    try { throw 77; } catch (int) {
        const Raised *now = *__current_exception();
        got = now && now->code == 0xe06d7363 && now->count >= 3 && *reinterpret_cast<int *>(now->info[1]) == 77;
    }
    say("__current_exception", got == 1);
    u32 lock[12] = {};
    say("__vcrt_InitializeCriticalSectionEx", __vcrt_InitializeCriticalSectionEx(lock, 4000, 0) == 1);
}

static void versions()
{
    void *const place = &failures;
    say("pointers in disguise", _decode_pointer(_encode_pointer(place)) == place && _decode_pointer(_encoded_null()) == nullptr);
    void *const block = _malloc_crt(100);
    say("_malloc_crt", block != nullptr);
    free(block);
    _crt_debugger_hook(1);
    say("start-up helpers", !__CppXcptFilter(0xc0000005, nullptr) && __crtGetShowWindowMode() == 10 && _getmaxstdio() == 512 && _set_SSE2_enable(1) == 1);
    char *path = nullptr;
    say("the program's path and words", !_get_pgmptr(&path) && path == _pgmptr && path[1] == ':' && __argc >= 1);
    texts();
    classes();
    handlers();
}
