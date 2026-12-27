/* The wide half of the C++ library for a 16-bit wchar_t. The system's libc++ is built for a 32-bit one, so
 * a program with -fshort-wchar cannot call it. These copies are linked into the game and found before it. */
#include <fstream>
#include <iostream>
#include <locale>
#include <sstream>
#include <string>

namespace {

using std::ctype_base;
using std::mbstate_t;

wchar_t byte_to_wide(char c) { return (unsigned char)c; }

/* Characters are classed as in the C locale; the range functions are the ones that touch memory. */
struct WideCtype : std::ctype<wchar_t> {
    static const std::ctype<char> &narrow_type() { return std::use_facet<std::ctype<char>>(std::locale::classic()); }
    static bool has(mask m, wchar_t c) { return c < 0x80 && narrow_type().is(m, (char)c); }
    bool do_is(mask m, wchar_t c) const override { return has(m, c); }
    const wchar_t *do_is(const wchar_t *low, const wchar_t *high, mask *out) const override
    {
        for (; low != high; ++low, ++out) *out = *low < 0x80 ? narrow_type().table()[*low] : 0;
        return high;
    }
    const wchar_t *do_scan_is(mask m, const wchar_t *low, const wchar_t *high) const override
    {
        while (low != high && !has(m, *low)) ++low;
        return low;
    }
    const wchar_t *do_scan_not(mask m, const wchar_t *low, const wchar_t *high) const override
    {
        while (low != high && has(m, *low)) ++low;
        return low;
    }
    wchar_t do_toupper(wchar_t c) const override { return c >= 'a' && c <= 'z' ? c - 32 : c; }
    wchar_t do_tolower(wchar_t c) const override { return c >= 'A' && c <= 'Z' ? c + 32 : c; }
    const wchar_t *do_toupper(wchar_t *low, const wchar_t *high) const override
    {
        for (; low != high; ++low) *low = do_toupper(*low);
        return high;
    }
    const wchar_t *do_tolower(wchar_t *low, const wchar_t *high) const override
    {
        for (; low != high; ++low) *low = do_tolower(*low);
        return high;
    }
    wchar_t do_widen(char c) const override { return byte_to_wide(c); }
    const char *do_widen(const char *low, const char *high, wchar_t *out) const override
    {
        while (low != high) *out++ = byte_to_wide(*low++);
        return high;
    }
    char do_narrow(wchar_t c, char fallback) const override { return c < 0x100 ? (char)c : fallback; }
    const wchar_t *do_narrow(const wchar_t *low, const wchar_t *high, char fallback, char *out) const override
    {
        while (low != high) *out++ = do_narrow(*low++, fallback);
        return high;
    }
};

/* The Windows C locale stores one byte for each character and refuses characters that need more. */
struct WideCodec : std::codecvt<wchar_t, char, mbstate_t> {
    result do_out(mbstate_t &, const wchar_t *from, const wchar_t *end, const wchar_t *&next, char *to, char *to_end,
                  char *&to_next) const override
    {
        while (from != end && to != to_end && *from < 0x100) *to++ = (char)*from++;
        next = from, to_next = to;
        return from == end ? ok : to == to_end ? partial : error;
    }
    result do_in(mbstate_t &, const char *from, const char *end, const char *&next, wchar_t *to, wchar_t *to_end,
                 wchar_t *&to_next) const override
    {
        while (from != end && to != to_end) *to++ = byte_to_wide(*from++);
        next = from, to_next = to;
        return from == end ? ok : partial;
    }
    result do_unshift(mbstate_t &, char *to, char *, char *&next) const override { return next = to, noconv; }
    int do_encoding() const noexcept override { return 1; }
    bool do_always_noconv() const noexcept override { return false; }
    int do_length(mbstate_t &, const char *from, const char *end, size_t most) const override
    {
        return (int)std::min((size_t)(end - from), most);
    }
    int do_max_length() const noexcept override { return 1; }
};

struct WideNumbers : std::numpunct<wchar_t> {
    wchar_t do_decimal_point() const override { return L'.'; }
    wchar_t do_thousands_sep() const override { return L','; }
    std::string do_grouping() const override { return ""; }
    std::wstring do_truename() const override { return L"true"; }
    std::wstring do_falsename() const override { return L"false"; }
};

/* New streams copy the global locale, so this must run before the game makes any. */
[[gnu::constructor]] void install()
{
    std::locale wide(std::locale::classic(), new WideCtype);
    wide = std::locale(wide, new WideCodec);
    wide = std::locale(wide, new WideNumbers);
    wide = std::locale(wide, new std::num_get<wchar_t>);
    wide = std::locale(wide, new std::num_put<wchar_t>);
    std::locale::global(wide);
}

/* Characters outside ASCII end a number, as they would in the wide text. */
std::string narrow(const std::wstring &text)
{
    std::string out;
    for (wchar_t c : text) out += c < 0x80 ? (char)c : '\x7f';
    return out;
}

std::wstring widen(const std::string &text) { return std::wstring(text.begin(), text.end()); }

} // namespace

namespace std {

template class basic_string<wchar_t>;
template class basic_streambuf<wchar_t>;
template class basic_ios<wchar_t>;
template class basic_istream<wchar_t>;
template class basic_ostream<wchar_t>;
template class basic_iostream<wchar_t>;
template class basic_stringbuf<wchar_t>;
template class basic_filebuf<wchar_t>;
template struct __num_get<wchar_t>;
template struct __num_put<wchar_t>;
template class num_get<wchar_t>;
template class num_put<wchar_t>;

} // namespace std

/* New definitions, unlike the templates above, must name the library's inner namespace, or the game gets the system's. */
_LIBCPP_BEGIN_NAMESPACE_STD

wstring to_wstring(int value) { return widen(to_string(value)); }
wstring to_wstring(unsigned value) { return widen(to_string(value)); }
wstring to_wstring(long value) { return widen(to_string(value)); }
wstring to_wstring(unsigned long value) { return widen(to_string(value)); }
wstring to_wstring(long long value) { return widen(to_string(value)); }
wstring to_wstring(unsigned long long value) { return widen(to_string(value)); }
wstring to_wstring(float value) { return widen(to_string(value)); }
wstring to_wstring(double value) { return widen(to_string(value)); }
wstring to_wstring(long double value) { return widen(to_string(value)); }

#define PARSE_WHOLE(type, name) \
    type name(const wstring &text, size_t *used, int base) { return name(narrow(text), used, base); }
#define PARSE_REAL(type, name) \
    type name(const wstring &text, size_t *used) { return name(narrow(text), used); }
PARSE_WHOLE(int, stoi)
PARSE_WHOLE(long, stol)
PARSE_WHOLE(unsigned long, stoul)
PARSE_WHOLE(long long, stoll)
PARSE_WHOLE(unsigned long long, stoull)
PARSE_REAL(float, stof)
PARSE_REAL(double, stod)
PARSE_REAL(long double, stold)

_LIBCPP_END_NAMESPACE_STD
