// The text functions of Microsoft's C library, for 64-bit programs: 8-bit and wide, letters, numbers in text, and printf to memory.
#include "crt64.h"

#include <cmath>
#include <cstdio>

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
    static thread_local T *next;
    return word(text, between, &next);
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
    return static_cast<T *>(std::memcpy(std::malloc(size), text, size));
}
template <class T> static int compare(const T *a, const T *b) { return compared64(a, b, ~0ull, false); }
template <class T> static int compare_part(const T *a, const T *b, size_t n) { return compared64(a, b, n, false); }
template <class T> static int compare_fold(const T *a, const T *b) { return compared64(a, b, ~0ull, true); }
template <class T> static int compare_fold_part(const T *a, const T *b, size_t n) { return compared64(a, b, n, true); }

// The _s forms empty the text and give a number when it does not fit.
static int refused(int error) { return *crt_errno64() = error; }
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
static const unsigned short *own___pctype_func()
{
    static unsigned short kinds[257];
    if (!kinds[1]) for (int c = 0; c < 256; ++c) kinds[c + 1] = static_cast<unsigned short>(kind_of(c));
    return kinds + 1;
}
static const unsigned short *own__pctype() { return own___pctype_func(); }
static int own___ismbblead(unsigned) { return 0; }

// -- Locales: only the C one ------------------------------------------------------------------------------------------

static const char *own_setlocale(int, const char *name) { return !name || !*name || !std::strcmp(name, "C") ? "C" : nullptr; }
static const WCHAR *own__wsetlocale(int, const WCHAR *name)
{
    static const WCHAR c[] = {'C', 0};
    return !name || !*name || (*name == 'C' && !name[1]) ? c : nullptr;
}
struct Lconv { const char *texts[10]; char numbers[8]; const WCHAR *wide[8]; };
static const Lconv *own_localeconv()
{
    static const WCHAR none[] = {0}, dot[] = {'.', 0};
    static const Lconv c = {{".", "", "", "", "", "", "", "", "", ""}, {127, 127, 127, 127, 127, 127, 127, 127}, {dot, none, none, none, none, none, none, none}};
    return &c;
}
static unsigned own____lc_codepage_func() { return 0; }
static int own____mb_cur_max_func() { return 1; }
static const void *own____lc_locale_name_func() { static const void *const none[6] = {}; return none; }
static uint64_t own__create_locale(int, const char *) { return 0; }
static void own__free_locale(uint64_t) {}
static uint64_t own__get_current_locale() { return 0; }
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
    if (errno) *crt_errno64() = errno;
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
    if (errno) *crt_errno64() = errno;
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
template <class T> static int print(uint64_t options, T *out, size_t room, const T *format, void *, const uint64_t *rest)
{
    const auto text = format64(format, rest, options);
    const int count = static_cast<int>(text.size());
    if (!out) return count;
    const size_t n = std::min(room, text.size());
    std::memcpy(static_cast<void *>(out), text.data(), n * sizeof(T));
    if (n < room) out[n] = 0;
    else if (room && !(options & ENDS_ONLY_WITH_ROOM)) out[room - 1] = 0;
    if (options & TELLS_LENGTH) return count;
    return text.size() < room || (options & ENDS_ONLY_WITH_ROOM && text.size() == room) ? count : -1;
}
template <class T> static int print_s(uint64_t options, T *out, size_t room, const T *format, void *, const uint64_t *rest)
{
    const auto text = format64(format, rest, options);
    if (!out || !room) return refused(EINVAL), -1;
    if (text.size() >= room) return out[0] = 0, refused(ERANGE), -1;
    std::memcpy(static_cast<void *>(out), text.c_str(), (text.size() + 1) * sizeof(T));
    return static_cast<int>(text.size());
}
template <class T> static int print_part_s(uint64_t options, T *out, size_t room, size_t most, const T *format, void *, const uint64_t *rest)
{
    const auto text = format64(format, rest, options);
    if (!out || !room) return -1;
    const size_t n = std::min(text.size(), most);
    if (n >= room && most != ~0ull) return out[0] = 0, refused(ERANGE), -1;
    const size_t fits = std::min(n, room - 1);
    std::memcpy(static_cast<void *>(out), text.data(), fits * sizeof(T));
    out[fits] = 0;
    return fits < text.size() ? -1 : static_cast<int>(fits);
}
static int own___stdio_common_vsscanf(uint64_t options, const char *text, size_t room, const char *format, void *, const uint64_t *rest)
    { return scan64(text, room, format, rest, options & 1); }
static int scan_wide(const WCHAR *text, size_t room, const WCHAR *format, const uint64_t *rest, bool sizes)
    { return scan64(to_narrow64(text, length_up_to(text, room)).c_str(), ~0ull >> 1, to_narrow64(format, length(format)).c_str(), rest, sizes, true); }
static int own___stdio_common_vswscanf(uint64_t options, const WCHAR *text, size_t room, const WCHAR *format, void *, const uint64_t *rest)
    { return scan_wide(text, room, format, rest, options & 1); }

// msvcrt's own names, with the arguments behind the format or in a va_list.
template <class T> static const T *text_at(const Cpu64 *c, size_t i) { return reinterpret_cast<const T *>(argument64(c, i)); }
template <class T> static T *place_at(const Cpu64 *c, size_t i) { return reinterpret_cast<T *>(argument64(c, i)); }
static const uint64_t *rest_at(Cpu64 *c, size_t first) { return reinterpret_cast<const uint64_t *>(rest64(c, first)); }
static void answer(Cpu64 *c, int value) { finish64(c, static_cast<uint32_t>(value)); }
template <class T> static void raw_sprintf(Cpu64 *c) { answer(c, print<T>(FORMAT_OLD, place_at<T>(c, 0), 0x7fffffff, text_at<T>(c, 1), nullptr, rest_at(c, 2))); }
template <class T> static void raw_snprintf(Cpu64 *c)
    { answer(c, print<T>(FORMAT_OLD | ENDS_ONLY_WITH_ROOM, place_at<T>(c, 0), argument64(c, 1), text_at<T>(c, 2), nullptr, rest_at(c, 3))); }
template <class T> static void raw_sprintf_s(Cpu64 *c) { answer(c, print_s<T>(FORMAT_OLD, place_at<T>(c, 0), argument64(c, 1), text_at<T>(c, 2), nullptr, rest_at(c, 3))); }
template <class T> static void raw_snprintf_s(Cpu64 *c)
    { answer(c, print_part_s<T>(FORMAT_OLD, place_at<T>(c, 0), argument64(c, 1), argument64(c, 2), text_at<T>(c, 3), nullptr, rest_at(c, 4))); }
template <class T> static int vsprintf_old(T *out, const T *format, const uint64_t *rest) { return print(FORMAT_OLD, out, 0x7fffffff, format, nullptr, rest); }
template <class T> static int vsnprintf_old(T *out, size_t room, const T *format, const uint64_t *rest) { return print(FORMAT_OLD | ENDS_ONLY_WITH_ROOM, out, room, format, nullptr, rest); }
template <class T> static int vsprintf_s_old(T *out, size_t room, const T *format, const uint64_t *rest) { return print_s(FORMAT_OLD, out, room, format, nullptr, rest); }
template <class T> static int vsnprintf_s_old(T *out, size_t room, size_t most, const T *format, const uint64_t *rest) { return print_part_s(FORMAT_OLD, out, room, most, format, nullptr, rest); }
template <class T> static int count_old(const T *format, const uint64_t *rest) { return print<T>(FORMAT_OLD, nullptr, 0, format, nullptr, rest); }
template <class T> static void raw_scprintf(Cpu64 *c) { answer(c, count_old(text_at<T>(c, 0), rest_at(c, 1))); }
template <bool Sizes> static void raw_sscanf(Cpu64 *c) { answer(c, scan64(text_at<char>(c, 0), ~0ull >> 1, text_at<char>(c, 1), rest_at(c, 2), Sizes)); }
template <bool Sizes> static void raw_swscanf(Cpu64 *c) { answer(c, scan_wide(text_at<WCHAR>(c, 0), ~0ull >> 1, text_at<WCHAR>(c, 1), rest_at(c, 2), Sizes)); }

static const void *own_memchr(const void *block, int byte, size_t size) { return std::memchr(block, byte, size); }
static const char *own_strerror(int error) { return std::strerror(error); }
static int own_strerror_s(char *out, size_t room, int error) { return copied_part_s<char>(out, room, std::strerror(error), ~0ull), 0; }
static size_t own_strxfrm(char *to, const char *from, size_t room) { return copied_part_s(to, room, from, ~0ull), length(from); }

// One character at a time: code page 1252 has one byte for each.
static int own_mbtowc(WCHAR *out, const char *from, size_t room)
{
    if (!from) return 0;
    if (!room) return -1;
    const WCHAR wide = to_wide64(from, 1)[0];
    if (out) *out = wide;
    return *from != 0;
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

#define FORM64(name, ...) {name, automatic64<&__VA_ARGS__>, reinterpret_cast<const void *>(&__VA_ARGS__)}
#define FORMRAW64(name, ...) {name, raw64<&__VA_ARGS__>, reinterpret_cast<const void *>(&__VA_ARGS__)}
#define BOTH64(narrow, wide, function) FORM64(narrow, function<char>), FORM64(wide, function<WCHAR>)
#define BOTHRAW64(narrow, wide, function) FORMRAW64(narrow, function<char>), FORMRAW64(wide, function<WCHAR>)
#define KIND64(narrow, wide, kinds) FORM64(narrow, is_kind<kinds>), FORM64(wide, is_wide_kind<kinds>)
#define NUMBER64(name, wide_name, type) FORM64(name, whole_number<type, char>), FORM64(wide_name, whole_number<type, WCHAR>)
#define PLAIN64(name, wide_name, type) FORM64(name, plain_number<type, char>), FORM64(wide_name, plain_number<type, WCHAR>)
#define DIGITS64(name, wide_name, type) FORM64(name, number_text<type, char>), FORM64(name "_s", number_text_s<type, char>), \
    FORM64(wide_name, number_text<type, WCHAR>), FORM64(wide_name "_s", number_text_s<type, WCHAR>)
BRIDGE_TABLE64(guest_crt_text64) {
    OWN64(mbtowc), OWN64(mbrtowc), OWN64(mbrlen), OWN64(mbsrtowcs), OWN64(wctype), OWN64(iswctype), OWN64(_memccpy), OWN64(wctomb), OWN64(wcrtomb), OWN64(wctomb_s), OWN64(wcrtomb_s), OWN64(btowc), OWN64(wctob), OWN64(wcsxfrm), OWN64(_strset),
    BOTH64("strlen", "wcslen", length), BOTH64("strnlen", "wcsnlen", length_up_to), BOTH64("strcpy", "wcscpy", copied), BOTH64("strncpy", "wcsncpy", copied_part),
    BOTH64("strcat", "wcscat", joined), BOTH64("strncat", "wcsncat", joined_part), BOTH64("strchr", "wcschr", find), BOTH64("strrchr", "wcsrchr", find_last),
    BOTH64("strstr", "wcsstr", find_text), BOTH64("strpbrk", "wcspbrk", find_any), FORM64("strspn", span<char, true>), FORM64("wcsspn", span<WCHAR, true>),
    FORM64("strcspn", span<char, false>), FORM64("wcscspn", span<WCHAR, false>), BOTH64("strtok", "wcstok", next_word), BOTH64("strtok_s", "wcstok_s", word),
    BOTH64("_strlwr", "_wcslwr", lowered), BOTH64("_strupr", "_wcsupr", raised), BOTH64("_strlwr_s", "_wcslwr_s", lowered_s), BOTH64("_strupr_s", "_wcsupr_s", raised_s),
    BOTH64("_strrev", "_wcsrev", turned), BOTH64("_strdup", "_wcsdup", duplicate), BOTH64("strcmp", "wcscmp", compare), BOTH64("strcoll", "wcscoll", compare),
    BOTH64("strncmp", "wcsncmp", compare_part), BOTH64("_stricmp", "_wcsicmp", compare_fold), BOTH64("_strcmpi", "_wcsicoll", compare_fold),
    BOTH64("_strnicmp", "_wcsnicmp", compare_fold_part), BOTH64("strcpy_s", "wcscpy_s", copied_s), BOTH64("strcat_s", "wcscat_s", joined_s),
    BOTH64("strncpy_s", "wcsncpy_s", copied_part_s), BOTH64("strncat_s", "wcsncat_s", joined_part_s), OWN64(memchr),
    KIND64("isalpha", "iswalpha", ALPHA), KIND64("isupper", "iswupper", UPPER), KIND64("islower", "iswlower", LOWER), KIND64("isdigit", "iswdigit", DIGIT),
    KIND64("isxdigit", "iswxdigit", HEX), KIND64("isspace", "iswspace", SPACE), KIND64("ispunct", "iswpunct", PUNCT), KIND64("iscntrl", "iswcntrl", CONTROL),
    KIND64("isalnum", "iswalnum", ALPHA | DIGIT), KIND64("isgraph", "iswgraph", ALPHA | DIGIT | PUNCT), KIND64("isprint", "iswprint", ALPHA | DIGIT | PUNCT | BLANK),
    KIND64("isblank", "iswblank", BLANK), OWN64(tolower), OWN64(toupper), OWN64(towlower), OWN64(towupper), FORM64("_tolower", own_tolower), FORM64("_toupper", own_toupper),
    OWN64(_isctype), OWN64(__pctype_func), OWN64(_pctype), FORM64("_ismbblead", own___ismbblead), OWN64(setlocale), OWN64(_wsetlocale), OWN64(localeconv),
    OWN64(___lc_codepage_func), OWN64(___mb_cur_max_func), OWN64(___lc_locale_name_func), OWN64(_create_locale), OWN64(_free_locale), OWN64(_get_current_locale),
    OWN64(wcstombs), OWN64(mbstowcs), FORM64("wcstombs_s", converted_s<char, WCHAR>), FORM64("mbstowcs_s", converted_s<WCHAR, char>),
    PLAIN64("atoi", "_wtoi", int), PLAIN64("atol", "_wtol", int), PLAIN64("_atoi64", "_wtoi64", int64_t), PLAIN64("atoll", "_wtoll", int64_t),
    BOTH64("atof", "_wtof", plain_real), NUMBER64("strtol", "wcstol", int), NUMBER64("strtoul", "wcstoul", unsigned), NUMBER64("strtoll", "wcstoll", int64_t),
    NUMBER64("strtoull", "wcstoull", uint64_t), NUMBER64("_strtoi64", "_wcstoi64", int64_t), NUMBER64("_strtoui64", "_wcstoui64", uint64_t),
    FORM64("strtod", real_number<double, char>), FORM64("wcstod", real_number<double, WCHAR>), FORM64("strtof", real_number<float, char>), FORM64("wcstof", real_number<float, WCHAR>),
    DIGITS64("_itoa", "_itow", int), DIGITS64("_ltoa", "_ltow", int), DIGITS64("_ultoa", "_ultow", unsigned), DIGITS64("_i64toa", "_i64tow", int64_t),
    DIGITS64("_ui64toa", "_ui64tow", uint64_t), BOTH64("__stdio_common_vsprintf", "__stdio_common_vswprintf", print),
    BOTH64("__stdio_common_vsprintf_s", "__stdio_common_vswprintf_s", print_s), BOTH64("__stdio_common_vsnprintf_s", "__stdio_common_vsnwprintf_s", print_part_s),
    OWN64(__stdio_common_vsscanf), OWN64(__stdio_common_vswscanf), BOTHRAW64("sprintf", "_swprintf", raw_sprintf), BOTHRAW64("_snprintf", "_snwprintf", raw_snprintf),
    BOTHRAW64("sprintf_s", "swprintf_s", raw_sprintf_s), BOTHRAW64("_snprintf_s", "_snwprintf_s", raw_snprintf_s), BOTHRAW64("_scprintf", "_scwprintf", raw_scprintf),
    BOTH64("vsprintf", "_vswprintf", vsprintf_old), BOTH64("_vsnprintf", "_vsnwprintf", vsnprintf_old), BOTH64("vsprintf_s", "vswprintf_s", vsprintf_s_old),
    BOTH64("_vsnprintf_s", "_vsnwprintf_s", vsnprintf_s_old), BOTH64("_vscprintf", "_vscwprintf", count_old), FORMRAW64("swprintf", raw_snprintf<WCHAR>),
    FORM64("vswprintf", vsnprintf_old<WCHAR>), FORMRAW64("sscanf", raw_sscanf<false>), FORMRAW64("sscanf_s", raw_sscanf<true>), FORMRAW64("swscanf", raw_swscanf<false>),
    FORMRAW64("swscanf_s", raw_swscanf<true>), OWN64(strerror), OWN64(strerror_s), OWN64(strxfrm), {nullptr, nullptr, nullptr},
};
