// What Microsoft's C libraries of Visual C++ 2002 to 2013 (msvcr70 to msvcr120) have beyond msvcrt.dll. Both bridges take this in,
// bridge_crt_versions.cpp and bridge64_crt_versions.cpp, which say before how a program's arguments are reached: place_at, room_at,
// rest_at and answer. A name that only does what another one does is in crt_same.inc.
#include "crt_text.h"

// -- Text ---------------------------------------------------------------------------------------------------------------------------

template <class T> static T *set_part(T *text, int letter, size_t count)
{
    for (size_t i = 0; i < count && text[i]; ++i) text[i] = static_cast<T>(letter);
    return text;
}
template <class T> static T *set_all(T *text, int letter) { return set_part(text, letter, ~0ull); }
template <class T> static int set_part_s(T *text, size_t room, int letter, size_t count)
{
    if (!text || !room || length_up_to(text, room) == room) return refused(EINVAL);
    return set_part(text, letter, count), 0;
}
template <class T> static int set_all_s(T *text, size_t room, int letter) { return set_part_s(text, room, letter, ~0ull); }

// printf with a locale before the arguments, and swprintf as the standard has it, with the room: vswprintf of these versions'
// headers is _vswprintf_c_l in the library.
template <class T> static int vsprintf_l(T *out, const T *format, void *locale, Rest rest) { return print<T>(FORMAT_OLD, out, 0x7fffffff, format, locale, rest); }
template <class T> static int vsnprintf_l(T *out, size_t room, const T *format, void *locale, Rest rest)
    { return print<T>(FORMAT_OLD | ENDS_ONLY_WITH_ROOM, out, room, format, locale, rest); }
template <class T> static int vsprintf_s_l(T *out, size_t room, const T *format, void *locale, Rest rest) { return print_s<T>(FORMAT_OLD, out, room, format, locale, rest); }
template <class T> static int vsnprintf_s_l(T *out, size_t room, size_t most, const T *format, void *locale, Rest rest)
    { return print_part_s<T>(FORMAT_OLD, out, room, most, format, locale, rest); }
template <class T> static int vscprintf_l(const T *format, void *, Rest rest) { return static_cast<int>(crt_format(format, rest, FORMAT_OLD).size()); }
template <class T> static int vsprintf_c_l(T *out, size_t room, const T *format, void *locale, Rest rest) { return print<T>(FORMAT_OLD, out, room, format, locale, rest); }
template <class T> static int vsprintf_c(T *out, size_t room, const T *format, Rest rest) { return print<T>(FORMAT_OLD, out, room, format, nullptr, rest); }
template <class T, class C> static void sprintf_l(C *c) { answer(c, vsprintf_l<T>(place_at<T>(c, 0), place_at<T>(c, 1), nullptr, rest_at(c, 3))); }
template <class T, class C> static void snprintf_l(C *c) { answer(c, vsnprintf_l<T>(place_at<T>(c, 0), room_at(c, 1), place_at<T>(c, 2), nullptr, rest_at(c, 4))); }
template <class T, class C> static void sprintf_s_l(C *c) { answer(c, vsprintf_s_l<T>(place_at<T>(c, 0), room_at(c, 1), place_at<T>(c, 2), nullptr, rest_at(c, 4))); }
template <class T, class C> static void snprintf_s_l(C *c)
    { answer(c, vsnprintf_s_l<T>(place_at<T>(c, 0), room_at(c, 1), room_at(c, 2), place_at<T>(c, 3), nullptr, rest_at(c, 5))); }
template <class T, class C> static void scprintf_l(C *c) { answer(c, vscprintf_l<T>(place_at<T>(c, 0), nullptr, rest_at(c, 2))); }
template <class T, class C> static void sprintf_c(C *c) { answer(c, vsprintf_c<T>(place_at<T>(c, 0), room_at(c, 1), place_at<T>(c, 2), rest_at(c, 3))); }
template <class T, class C> static void sprintf_c_l(C *c) { answer(c, vsprintf_c<T>(place_at<T>(c, 0), room_at(c, 1), place_at<T>(c, 2), rest_at(c, 4))); }
template <bool Sizes, class C> static void sscanf_l(C *c) { answer(c, crt_scan(place_at<char>(c, 0), ~0ull >> 1, place_at<char>(c, 1), rest_at(c, 3), Sizes)); }
template <bool Sizes, class C> static void swscanf_l(C *c) { answer(c, scan_wide(place_at<WCHAR>(c, 0), ~0ull >> 1, place_at<WCHAR>(c, 1), rest_at(c, 3), Sizes)); }

// Numbers as text, with as many digits as asked for. The first two leave the point out and say where it is.
struct Digits { char text[400]; };
static char *digits_of(const char *format, double value, int count, int *point, int *below_zero)
{
    char text[400];
    std::snprintf(text, sizeof text, format, std::clamp(count, 0, 340), std::fabs(value));
    char *out = crt_own<Digits, struct NumberDigits>().text, *to = out;
    const char *exponent = std::strchr(text, 'e'), *dot = std::strchr(text, '.');
    *below_zero = std::signbit(value);
    if (exponent) *point = value ? std::atoi(exponent + 1) + 1 : 0;
    else *point = static_cast<int>(dot ? dot - text : static_cast<std::ptrdiff_t>(std::strlen(text)));
    const char *from = text;
    if (!exponent && text[0] == '0') { // below one: the zeros behind the point do not count either
        *point = 0;
        for (from = dot ? dot + 1 : text + 1; value && *from == '0'; ++from) --*point;
    }
    for (; *from && *from != 'e'; ++from) if (*from != '.') *to++ = *from;
    return *to = 0, out;
}
static char *own__ecvt(double value, int count, int *point, int *below_zero)
{
    char *out = digits_of("%.*e", value, count - 1, point, below_zero);
    return count > 0 ? out : (*out = 0, out);
}
static char *own__fcvt(double value, int count, int *point, int *below_zero) { return digits_of("%.*f", value, count, point, below_zero); }

static int own__ecvt_s(char *out, size_t room, double value, int count, int *point, int *below_zero)
{
    if (!out || !room || !point || !below_zero) return refused(EINVAL);
    return copied_s<char>(out, room, own__ecvt(value, count, point, below_zero));
}
static int own__fcvt_s(char *out, size_t room, double value, int count, int *point, int *below_zero)
{
    if (!out || !room || !point || !below_zero) return refused(EINVAL);
    return copied_s<char>(out, room, own__fcvt(value, count, point, below_zero));
}
static int own__gcvt_s(char *out, size_t room, double value, int count)
{
    char text[400];
    return out && room ? copied_s<char>(out, room, own__gcvt(value, count, text)) : refused(EINVAL);
}

// -- Errors as text -------------------------------------------------------------------------------------------------------------------

struct ErrorText { char narrow[200]; WCHAR wide[200]; };
static WCHAR *wide_error(const std::string &text)
{
    const std::u16string wide = to_wide64(text.data(), text.size());
    WCHAR *const out = crt_own<ErrorText, struct LastErrorText>().wide;
    const size_t n = std::min<size_t>(wide.size(), 199);
    return std::memcpy(out, wide.data(), n * 2), out[n] = 0, out;
}
static std::string last_error(const std::string &what) { return (what.empty() ? "" : what + ": ") + std::strerror(*crt_errno()) + "\n"; }
static char *own__strerror(const char *what)
{
    const std::string text = last_error(what ? what : "");
    char *const out = crt_own<ErrorText, struct LastErrorText>().narrow;
    const size_t n = std::min<size_t>(text.size(), 199);
    return std::memcpy(out, text.data(), n), out[n] = 0, out;
}
static WCHAR *own___wcserror(const WCHAR *what) { return wide_error(last_error(what ? to_narrow64(what, length(what)) : "")); }
static WCHAR *own__wcserror(int error) { return wide_error(std::strerror(error)); }
static int own__wcserror_s(WCHAR *out, size_t room, int error)
{
    if (!out || !room) return refused(EINVAL);
    return copied_part_s<WCHAR>(out, room, own__wcserror(error), ~0ull), 0;
}
static int own__strerror_s(char *out, size_t room, const char *what)
{
    if (!out || !room) return refused(EINVAL);
    return copied_part_s<char>(out, room, own__strerror(what), ~0ull), 0;
}

// -- The environment -------------------------------------------------------------------------------------------------------------------

static int own__wgetenv_s(size_t *needed, WCHAR *out, size_t room, const WCHAR *name)
{
    if (!needed || !name || (room && !out)) return refused(EINVAL);
    const char *value = std::getenv(to_narrow64(name, length(name)).c_str());
    const std::u16string text = value ? to_wide64(value, std::strlen(value)) : u"";
    *needed = value ? text.size() + 1 : 0;
    if (!value) return (room ? out[0] = 0 : 0), 0;
    if (!room) return 0;
    if (*needed > room) return out[0] = 0, refused(ERANGE);
    return std::memcpy(out, text.c_str(), *needed * 2), 0;
}
static int own__wputenv_s(const WCHAR *name, const WCHAR *value)
{
    if (!name || !value) return refused(EINVAL);
    const std::string key = to_narrow64(name, length(name)), text = to_narrow64(value, length(value));
    return text.empty() ? unsetenv(key.c_str()) : setenv(key.c_str(), text.c_str(), 1);
}

// -- The console ----------------------------------------------------------------------------------------------------------------------

static uint16_t own_getwchar()
{
    if (stdin->_r <= 0 && rr95_descriptor_is_pipe(0)) pipes::wait(0, false); // the other threads run until something comes
    const char one = static_cast<char>(std::getchar());
    return std::feof(stdin) ? 0xffff : to_wide64(&one, 1)[0];
}
static int own__putch(int c) { return std::putchar(c & 0xff); }
static uint16_t own__putwch(WCHAR c) { return std::fputs(to_narrow64(&c, 1).c_str(), stdout) < 0 ? 0xffff : c; }

// -- Starting, and settings --------------------------------------------------------------------------------------------------------------

template <class T> static T same_back(T value) { return value; } // a pointer in disguise is that pointer
static int own_nothing_to_do() { return 0; }
static int own__getmaxstdio() { return 512; } // as Microsoft documents it; the Mac's own limit is higher
static int own__setmaxstdio(int most) { return most >= 20 && most <= 2048 ? most : -1; }
static int own__set_SSE2_enable(int on) { return on != 0; }
static int own__get_doserrno(unsigned *out) { return out ? *out = GetLastError(), 0 : refused(EINVAL); }
static int own__set_doserrno(unsigned error) { return SetLastError(error), 0; }
static uint16_t own___crtGetShowWindowMode() { return 10; } // SW_SHOWDEFAULT: whoever started the program asked for nothing else
static int own___CppXcptFilter(unsigned, void *) { return 0; } // the search goes on, and ends with the program's last filter
