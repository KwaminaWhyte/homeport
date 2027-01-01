// The text functions of Microsoft's C library: 8-bit and wide, letters, numbers in text, and printf to memory. Both bridges take
// this in, bridge64_text.cpp and bridge_crt_text.cpp, after crt64.h or bridge_crt.h, which have what differs between them.
#include "crt_plain.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <limits>
#include <string>
#include <type_traits>
#include <vector>

// -- One written for both kinds of text ----------------------------------------------------------------------

template <class T> static size_t length(const T *text) { return text_length64(text); }
template <class T> static size_t length_up_to(const T *text, size_t most)
{
    size_t n = 0;
    while (n < most && text[n]) ++n;
    return n;
}
template <class T> static T *copied(T *to, const T *from) { return std::memmove(to, from, (length(from) + 1) * sizeof(T)), to; }
template <class T> static T *copied_part(T *to, const T *from, size_t count)
{
    const size_t n = length_up_to(from, count);
    std::memmove(to, from, n * sizeof(T));
    std::fill(to + n, to + count, T());
    return to;
}
template <class T> static T *joined(T *to, const T *from) { return copied(to + length(to), from), to; }
template <class T> static T *joined_part(T *to, const T *from, size_t count)
{
    T *end = to + length(to);
    const size_t n = length_up_to(from, count);
    std::memmove(end, from, n * sizeof(T));
    return end[n] = 0, to;
}
template <class T> static const T *find(const T *text, int letter)
{
    for (;; ++text) {
        if (*text == static_cast<T>(letter)) return text;
        if (!*text) return nullptr;
    }
}
template <class T> static const T *find_last(const T *text, int letter)
{
    const T *found = nullptr;
    for (;; ++text) {
        if (*text == static_cast<T>(letter)) found = text;
        if (!*text) return found;
    }
}
template <class T> static const T *find_text(const T *text, const T *part)
{
    const size_t n = length(part);
    for (;; ++text) {
        if (!compared64(text, part, n, false)) return text;
        if (!*text) return nullptr;
    }
}
template <class T, bool Of> static size_t span(const T *text, const T *set) // how many are of the set, or are not
{
    size_t n = 0;
    while (text[n] && (find(set, text[n]) != nullptr) == Of) ++n;
    return n;
}
template <class T> static const T *find_any(const T *text, const T *set) { return text += span<T, false>(text, set), *text ? text : nullptr; }
template <class T> static T *word(T *text, const T *between, T **next)
{
    if (!text && !(text = *next)) return nullptr;
    text += span<T, true>(text, between);
    if (!*text) return *next = nullptr, nullptr;
    T *end = text + span<T, false>(text, between);
    *next = *end ? end + 1 : nullptr;
    return *end = 0, text;
}
template <class T> static T *next_word(T *text, const T *between)
{
    return word(text, between, &crt_own<T *, struct NextWord>());
}
template <class T> static T *lowered(T *text)
{
    for (T *p = text; *p; ++p) if (*p >= 'A' && *p <= 'Z') *p = static_cast<T>(*p + 32);
    return text;
}
template <class T> static T *raised(T *text)
{
    for (T *p = text; *p; ++p) if (*p >= 'a' && *p <= 'z') *p = static_cast<T>(*p - 32);
    return text;
}
template <class T> static T *turned(T *text) { return std::reverse(text, text + length(text)), text; }
template <class T> static T *duplicate(const T *text)
{
    if (!text) return nullptr;
    const size_t size = (length(text) + 1) * sizeof(T);
    return static_cast<T *>(std::memcpy(crt_alloc(size), text, size));
}
template <class T> static int compare(const T *a, const T *b) { return compared64(a, b, ~0ull, false); }
template <class T> static int compare_part(const T *a, const T *b, size_t n) { return compared64(a, b, n, false); }
template <class T> static int compare_fold(const T *a, const T *b) { return compared64(a, b, ~0ull, true); }
template <class T> static int compare_fold_part(const T *a, const T *b, size_t n) { return compared64(a, b, n, true); }

// The _s forms empty the text and give a number when it does not fit.
static int refused(int error) { return *crt_errno() = error; }
template <class T> static int put(T *out, size_t room, size_t at, const T *from, size_t count)
{
    if (!out || !room) return refused(EINVAL);
    if (!from) return out[0] = 0, refused(EINVAL);
    const size_t n = length_up_to(from, count);
    if (at + n >= room) {
        if (count == ~0ull && at + 1 < room && n != length_up_to(from, ~0ull)) return refused(80);
        return out[0] = 0, refused(ERANGE);
    }
    std::memmove(out + at, from, n * sizeof(T));
    return out[at + n] = 0, 0;
}
template <class T> static int copied_s(T *out, size_t room, const T *from) { return put(out, room, 0, from, ~0ull); }
template <class T> static int joined_s(T *out, size_t room, const T *from) { return put(out, room, length_up_to(out, room), from, ~0ull); }
template <class T> static int part_s(T *out, size_t room, size_t at, const T *from, size_t count)
{
    if (count != ~0ull) return put(out, room, at, from, count); // _TRUNCATE: as much as there is room for
    if (!out || !room || !from || at >= room) return refused(EINVAL);
    const size_t n = length_up_to(from, room - at);
    const bool cut = n == room - at;
    put(out, room, at, from, cut ? n - 1 : n);
    return cut ? 80 /* STRUNCATE */ : 0;
}
template <class T> static int copied_part_s(T *out, size_t room, const T *from, size_t count) { return part_s(out, room, 0, from, count); }
template <class T> static int joined_part_s(T *out, size_t room, const T *from, size_t count) { return part_s(out, room, length_up_to(out, room), from, count); }
template <class T> static int lowered_s(T *text, size_t room) { return length_up_to(text, room) < room ? lowered(text), 0 : refused(EINVAL); }
template <class T> static int raised_s(T *text, size_t room) { return length_up_to(text, room) < room ? raised(text), 0 : refused(EINVAL); }

// -- Letters ------------------------------------------------------------------------------------------------------

enum { UPPER = 1, LOWER = 2, DIGIT = 4, SPACE = 8, PUNCT = 16, CONTROL = 32, BLANK = 64, HEX = 128, ALPHA = 0x100 };
static int kind_of(int c)
{
    if (c < 0 || c > 127) return 0;
    if (c >= '0' && c <= '9') return DIGIT | HEX;
    if (c >= 'A' && c <= 'Z') return UPPER | ALPHA | (c <= 'F' ? HEX : 0);
    if (c >= 'a' && c <= 'z') return LOWER | ALPHA | (c <= 'f' ? HEX : 0);
    if (c == ' ') return SPACE | BLANK;
    if (c < 32 || c == 127) return CONTROL | (c >= 9 && c <= 13 ? SPACE : 0) | (c == 9 ? BLANK : 0);
    return PUNCT;
}
template <int Kinds> static int is_kind(int c) { return kind_of(c) & Kinds; }
template <int Kinds> static int is_wide_kind(uint16_t c) // above 127: the letters of Latin-1
{
    if (c < 128) return kind_of(c) & Kinds;
    const int kind = c < 0xc0 || c == 0xd7 || c == 0xf7 ? 0 : c < 0xdf ? UPPER | ALPHA : c < 0x100 ? LOWER | ALPHA : ALPHA;
    return kind & Kinds;
}
static int own_tolower(int c) { return c >= 'A' && c <= 'Z' ? c + 32 : c; }
static int own_toupper(int c) { return c >= 'a' && c <= 'z' ? c - 32 : c; }
static uint16_t own_towlower(uint16_t c) { return static_cast<uint16_t>(small_letter64(c)); }
static uint16_t own_towupper(uint16_t c) { return static_cast<uint16_t>((c >= 'a' && c <= 'z') || (c >= 0xe0 && c <= 0xfe && c != 0xf7) ? c - 32 : c); }
static int own__isctype(int c, int mask) { return kind_of(c) & mask; }
static int own___ismbblead(unsigned c) { return kit_lead_byte(CP_ACP, static_cast<BYTE>(c)) ? 4 : 0; } // _M1

// -- Locales: the C one, and the program's own when its page is not 1252 -------------------------------------------------

static bool own_language; // chosen with setlocale
static const char *own_setlocale(int, const char *name)
{
    static const std::string own = kit_own_page() ? kit_own_page()->name + ("." + std::to_string(GetACP())) : "";
    const std::string language = own.substr(0, own.find('_')), page = own.substr(std::min(own.size(), own.find('.')));
    if (name && !std::strcmp(name, "C")) own_language = false;
    else if (name && !own.empty() && (!*name || name == own || name == page || !strncasecmp(name, language.c_str(), language.size()))) own_language = true;
    else if (name && *name) return nullptr;
    return own_language ? own.c_str() : "C";
}
static const WCHAR *own__wsetlocale(int kind, const WCHAR *name)
{
    static std::u16string answer;
    const char *now = own_setlocale(kind, name ? to_narrow64(name, length(name)).c_str() : nullptr);
    if (now) answer = to_wide64(now, std::strlen(now));
    return now ? reinterpret_cast<const WCHAR *>(answer.c_str()) : nullptr;
}
static unsigned own____lc_codepage_func() { return own_language ? GetACP() : 0; }
static int own____mb_cur_max_func() { return own_language && kit_own_page()->leads[1] ? 2 : 1; }
static size_t converted(char *out, const WCHAR *from, size_t room)
{
    const std::string text = to_narrow64(from, length(from));
    if (out) std::memcpy(out, text.c_str(), std::min(room, text.size() + 1));
    return out ? std::min(room, text.size()) : text.size();
}
static size_t converted(WCHAR *out, const char *from, size_t room)
{
    const std::u16string text = to_wide64(from, length(from));
    if (out) std::memcpy(out, text.c_str(), std::min(room, text.size() + 1) * 2);
    return out ? std::min(room, text.size()) : text.size();
}
static size_t own_wcstombs(char *out, const WCHAR *from, size_t room) { return converted(out, from, room); }
static size_t own_mbstowcs(WCHAR *out, const char *from, size_t room) { return converted(out, from, room); }
template <class To, class From> static int converted_s(size_t *made, To *out, size_t room, const From *from, size_t most)
{
    size_t count = std::min(converted(static_cast<To *>(nullptr), from, 0), most);
    if (out) {
        const bool cut = count >= room;
        if (cut && most != ~0ull) return (room ? out[0] = 0 : 0), refused(ERANGE);
        if (cut) count = room - 1;
        converted(out, from, count);
        out[count] = 0;
        if (made) *made = count + 1;
        return cut ? 80 : 0;
    }
    if (made) *made = count + 1;
    return 0;
}

#include "crt_letters.h"

// -- Numbers in text -------------------------------------------------------------------------------------------------------

// Everything a number can be made of has 8 bits, so wide text is looked at as if it had, as far as that goes.
template <class T> static std::string start_of(const T *text)
{
    std::string out;
    for (size_t i = 0; text[i] && static_cast<unsigned>(static_cast<std::make_unsigned_t<std::conditional_t<sizeof(T) == 1, char, short>>>(text[i])) < 128 && i < 400; ++i) out += static_cast<char>(text[i]);
    return out;
}
template <class R, class T> static R whole_number(const T *text, T **end, int base) // stops at the largest that R holds
{
    const std::string all = start_of(text);
    char *stop;
    R value;
    errno = 0;
    if constexpr (std::is_signed_v<R>) {
        const long long wide = std::strtoll(all.c_str(), &stop, base);
        value = static_cast<R>(std::clamp<long long>(wide, std::numeric_limits<R>::min(), std::numeric_limits<R>::max()));
        if (value != wide) errno = ERANGE;
    } else {
        const unsigned long long wide = std::strtoull(all.c_str(), &stop, base);
        value = static_cast<R>(wide);
        const bool minus = all.find('-') < static_cast<size_t>(stop - all.c_str());
        if ((minus ? 0 - wide : wide) > std::numeric_limits<R>::max()) value = std::numeric_limits<R>::max(), errno = ERANGE;
    }
    if (errno) *crt_errno() = errno;
    if (end) *end = const_cast<T *>(text) + (stop - all.c_str());
    return value;
}
template <class R, class T> static R plain_number(const T *text) { return whole_number<R>(text, static_cast<T **>(nullptr), 10); }
template <class R, class T> static R real_number(const T *text, T **end)
{
    const std::string all = start_of(text);
    char *stop;
    errno = 0;
    const R value = std::is_same_v<R, float> ? static_cast<R>(std::strtof(all.c_str(), &stop)) : static_cast<R>(std::strtod(all.c_str(), &stop));
    if (errno) *crt_errno() = errno;
    if (end) *end = const_cast<T *>(text) + (stop - all.c_str());
    return value;
}
template <class T> static double plain_real(const T *text) { return real_number<double>(text, static_cast<T **>(nullptr)); }
template <class V, class T> static T *number_text(V value, T *out, int base)
{
    T digits[66];
    int n = 0;
    const bool minus = std::is_signed_v<V> && base == 10 && value < 0;
    uint64_t rest = minus ? 0 - static_cast<uint64_t>(value) : static_cast<uint64_t>(static_cast<std::make_unsigned_t<V>>(value));
    do digits[n++] = static_cast<T>("0123456789abcdefghijklmnopqrstuvwxyz"[rest % static_cast<unsigned>(base)]); while (rest /= static_cast<unsigned>(base));
    T *p = out;
    if (minus) *p++ = '-';
    while (n) *p++ = digits[--n];
    return *p = 0, out;
}
template <class V, class T> static int number_text_s(V value, T *out, size_t room, int base)
{
    T text[68];
    return copied_s(out, room, number_text(value, text, base));
}

// -- printf into memory ------------------------------------------------------------------------------------------------------

enum { ENDS_ONLY_WITH_ROOM = 1, TELLS_LENGTH = 2 };
template <class T> static int print(uint64_t options, T *out, size_t room, const T *format, void *, Rest rest)
{
    const auto text = crt_format(format, rest, options);
    const int count = static_cast<int>(text.size());
    if (!out) return count;
    const size_t n = std::min(room, text.size());
    std::memcpy(static_cast<void *>(out), text.data(), n * sizeof(T));
    if (n < room) out[n] = 0;
    else if (room && !(options & ENDS_ONLY_WITH_ROOM)) out[room - 1] = 0;
    if (options & TELLS_LENGTH) return count;
    return text.size() < room || (options & ENDS_ONLY_WITH_ROOM && text.size() == room) ? count : -1;
}
template <class T> static int print_s(uint64_t options, T *out, size_t room, const T *format, void *, Rest rest)
{
    const auto text = crt_format(format, rest, options);
    if (!out || !room) return refused(EINVAL), -1;
    if (text.size() >= room) return out[0] = 0, refused(ERANGE), -1;
    std::memcpy(static_cast<void *>(out), text.c_str(), (text.size() + 1) * sizeof(T));
    return static_cast<int>(text.size());
}
template <class T> static int print_part_s(uint64_t options, T *out, size_t room, size_t most, const T *format, void *, Rest rest)
{
    const auto text = crt_format(format, rest, options);
    if (!out || !room) return -1;
    const size_t n = std::min(text.size(), most);
    if (n >= room && most != ~0ull) return out[0] = 0, refused(ERANGE), -1;
    const size_t fits = std::min(n, room - 1);
    std::memcpy(static_cast<void *>(out), text.data(), fits * sizeof(T));
    out[fits] = 0;
    return fits < text.size() ? -1 : static_cast<int>(fits);
}
static int own___stdio_common_vsscanf(uint64_t options, const char *text, size_t room, const char *format, void *, Rest rest)
    { return crt_scan(text, room, format, rest, options & 1); }
static int scan_wide(const WCHAR *text, size_t room, const WCHAR *format, Rest rest, bool sizes)
    { return crt_scan(to_narrow64(text, length_up_to(text, room)).c_str(), ~0ull >> 1, to_narrow64(format, length(format)).c_str(), rest, sizes, true); }
static int own___stdio_common_vswscanf(uint64_t options, const WCHAR *text, size_t room, const WCHAR *format, void *, Rest rest)
    { return scan_wide(text, room, format, rest, options & 1); }

template <class T> static int vsprintf_old(T *out, const T *format, Rest rest) { return print(FORMAT_OLD, out, 0x7fffffff, format, nullptr, rest); }
template <class T> static int vsnprintf_old(T *out, size_t room, const T *format, Rest rest) { return print(FORMAT_OLD | ENDS_ONLY_WITH_ROOM, out, room, format, nullptr, rest); }
template <class T> static int vsprintf_s_old(T *out, size_t room, const T *format, Rest rest) { return print_s(FORMAT_OLD, out, room, format, nullptr, rest); }
template <class T> static int vsnprintf_s_old(T *out, size_t room, size_t most, const T *format, Rest rest) { return print_part_s(FORMAT_OLD, out, room, most, format, nullptr, rest); }
template <class T> static int count_old(const T *format, Rest rest) { return print<T>(FORMAT_OLD, nullptr, 0, format, nullptr, rest); }

// printf with arguments by their number, "%2$s %1$d": the format without the numbers, and the arguments in the order it wants them.
template <class T> static size_t place_in(const T *&p) // the number before a $, or 0
{
    const T *q = p;
    size_t number = 0;
    while (*q >= '0' && *q <= '9' && number < 1000) number = number * 10 + static_cast<size_t>(*q++ - '0');
    return *q == '$' && number <= 100 ? p = q + 1, number : 0;
}
template <class T> static int print_places(uint64_t options, T *out, size_t room, const T *format, void *locale, Rest rest)
{
    using Slot = std::remove_cv_t<std::remove_reference_t<decltype(*rest)>>;
    std::vector<T> plain;
    std::vector<size_t> taken;
    size_t slots[101] = {}, with = 0, without = 0; // a 32-bit program has two for a double and for a number of 64 bits
    for (const T *p = format; *p;) {
        plain.push_back(*p);
        if (*p++ != '%') continue;
        if (*p == '%') { plain.push_back(*p++); continue; }
        const size_t value = place_in(p);
        ++(value ? with : without);
        int longs = 0;
        T last = 0;
        for (bool done = false; *p && !done;) {
            const T c = last = *p++;
            plain.push_back(c);
            if (const size_t n = c == '*' ? place_in(p) : 0) taken.push_back(n), slots[n] = std::max<size_t>(slots[n], 1);
            longs = c == 'l' ? longs + 1 : c == 'j' || (c == 'I' && p[0] == '6' && p[1] == '4') ? 2 : longs;
            done = c > 0 && c < 128 && std::strchr("cCdiouxXeEfFgGaAnpsSZ", c);
        }
        if (!value) continue;
        const bool real = last && std::strchr("eEfFgGaA", last), whole = last && std::strchr("diouxX", last);
        taken.push_back(value), slots[value] = std::max<size_t>(slots[value], sizeof(Slot) == 4 && (real || (whole && longs > 1)) ? 2 : 1);
    }
    if (with && without) return refused(EINVAL), -1;
    std::vector<Slot> ordered;
    for (const size_t n : taken) {
        size_t start = 0;
        for (size_t i = 1; i < n; ++i) start += std::max<size_t>(slots[i], 1);
        for (size_t i = 0; i < slots[n]; ++i) ordered.push_back(rest[start + i]);
    }
    plain.push_back(0);
    if (with) format = plain.data(), rest = ordered.data();
    return out && !(options & (ENDS_ONLY_WITH_ROOM | TELLS_LENGTH)) ? print_s(options, out, room, format, locale, rest) : print(options, out, room, format, locale, rest);
}
template <class T> static int vsprintf_p_old(T *out, size_t room, const T *format, Rest rest) { return print_places(FORMAT_OLD, out, room, format, nullptr, rest); }

static const void *own_memchr(const void *block, int byte, size_t size) { return std::memchr(block, byte, size); }
static const char *own_strerror(int error) { return std::strerror(error); }
static int own_strerror_s(char *out, size_t room, int error) { return copied_part_s<char>(out, room, std::strerror(error), ~0ull), 0; }
static size_t own_strxfrm(char *to, const char *from, size_t room) { return copied_part_s(to, room, from, ~0ull), length(from); }

// One character at a time.
static int own_mbtowc(WCHAR *out, const char *from, size_t room)
{
    if (!from) return 0;
    if (!room) return -1;
    const int size = kit_letter_size(from, static_cast<int>(std::min<size_t>(room, 2)));
    const WCHAR wide = to_wide64(from, static_cast<size_t>(size))[0];
    if (out) *out = wide;
    return *from ? size : 0;
}
static size_t own_mbrtowc(WCHAR *out, const char *from, size_t room, void *) { return !from ? 0 : !room ? ~1ull : static_cast<size_t>(own_mbtowc(out, from, room)); }
static size_t own_mbrlen(const char *from, size_t room, void *) { return !from ? 0 : !room ? ~1ull : static_cast<size_t>(own_mbtowc(nullptr, from, room)); }
static size_t own_mbsrtowcs(WCHAR *out, const char **from, size_t room, void *)
{
    const size_t made = converted(out, *from, room);
    if (out) *from = made < room ? nullptr : *from + made;
    return made;
}
static uint16_t own_wctype(const char *name) // the kinds by name, for iswctype
{
    static const struct { const char *name; int kinds; } all[] = {{"alpha", ALPHA | UPPER | LOWER}, {"upper", UPPER}, {"lower", LOWER}, {"digit", DIGIT}, {"xdigit", HEX}, {"space", SPACE},
        {"punct", PUNCT}, {"cntrl", CONTROL}, {"blank", BLANK}, {"alnum", ALPHA | UPPER | LOWER | DIGIT}, {"print", ALPHA | UPPER | LOWER | DIGIT | PUNCT | BLANK},
        {"graph", ALPHA | UPPER | LOWER | DIGIT | PUNCT}};
    for (const auto &one : all) if (!std::strcmp(one.name, name)) return static_cast<uint16_t>(one.kinds);
    return 0;
}
static int own_iswctype(uint16_t c, uint16_t kinds)
{
    if (c < 128) return kind_of(c) & kinds;
    int mine = 0;
    if (is_wide_kind<UPPER>(c)) mine |= UPPER;
    if (is_wide_kind<LOWER>(c)) mine |= LOWER;
    if (is_wide_kind<ALPHA>(c)) mine |= ALPHA;
    return mine & kinds;
}
static void *own__memccpy(void *out, const void *from, int end, size_t room) { return memccpy(out, from, end, room); }
static int own_wctomb(char *out, WCHAR c) { return out ? *out = to_narrow64(&c, 1)[0], 1 : 0; }
static size_t own_wcrtomb(char *out, WCHAR c, void *) { return out ? *out = to_narrow64(&c, 1)[0], 1 : 1; }
static int own_wctomb_s(int *size, char *out, size_t room, WCHAR c)
{
    if (out && !room) return refused(ERANGE);
    const int made = own_wctomb(out, c);
    return size ? *size = made, 0 : 0;
}
static int own_wcrtomb_s(size_t *size, char *out, size_t room, WCHAR c, void *)
{
    if (out && !room) return refused(ERANGE);
    const size_t made = own_wcrtomb(out, c, nullptr);
    return size ? *size = made, 0 : 0;
}
static uint16_t own_btowc(int c)
{
    const char one = static_cast<char>(c);
    return c < 0 ? 0xffff : to_wide64(&one, 1)[0];
}
static int own_wctob(WCHAR c) { return static_cast<uint8_t>(to_narrow64(&c, 1)[0]); }
static size_t own_wcsxfrm(WCHAR *to, const WCHAR *from, size_t room) { return copied_part_s(to, room, from, ~0ull), length(from); }
static char *own__strset(char *text, int c) { return static_cast<char *>(std::memset(text, c, std::strlen(text))); }
static char *own__gcvt(double value, int count, char *out)
{
    std::string text = crt_format(("%." + std::to_string(std::clamp(count, 0, 340)) + "g").c_str(), reinterpret_cast<Rest>(&value), FORMAT_OLD);
    if (text.find_first_of(".#") == std::string::npos) text.insert(std::min(text.find('e'), text.size()), "."); // it always has a point
    return std::strcpy(out, text.c_str());
}
