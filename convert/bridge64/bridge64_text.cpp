// The text functions of Microsoft's C library, for 64-bit programs. What they do is in crt_text.h.
#include "crt64.h"

#include "crt_text.h"

#include <vector>

static const unsigned short *own___pctype_func()
{
    static unsigned short kinds[257];
    if (!kinds[1]) for (int c = 0; c < 256; ++c) kinds[c + 1] = static_cast<unsigned short>(kind_of(c));
    return kinds + 1;
}
static const unsigned short *own__pctype() { return own___pctype_func(); }
struct Lconv { const char *texts[10]; char numbers[8]; const WCHAR *wide[8]; };
static const Lconv *own_localeconv()
{
    static const WCHAR none[] = {0}, dot[] = {'.', 0};
    static const Lconv c = {{".", "", "", "", "", "", "", "", "", ""}, {127, 127, 127, 127, 127, 127, 127, 127}, {dot, none, none, none, none, none, none, none}};
    return &c;
}
static const void *own____lc_locale_name_func() { static const void *const none[6] = {}; return none; }
// There is one locale, "C". Whoever makes one by a name that setlocale knows gets it, and none by another name, as Windows does.
// The functions with _l get it as their last argument, which those without do not look at.
// Programs also look into it themselves: Microsoft's header has isupper and its like as code that reads the first of its parts.
struct Letters { const unsigned short *kinds; int longest; unsigned code_page; }; // __crt_locale_data_public
struct Locale { const Letters *letters; const void *characters; };
static const Locale *own__get_current_locale()
{
    static const Letters letters = {own___pctype_func(), 1, 0};
    static const Locale only = {&letters, nullptr};
    return &only;
}
static const Locale *own__create_locale(int kinds, const char *name)
    { return kinds >= 0 && kinds <= 5 && name && own_setlocale(kinds, name) ? own__get_current_locale() : nullptr; }
static const Locale *own__wcreate_locale(int kinds, const WCHAR *name) { return name ? own__create_locale(kinds, narrow64(name).c_str()) : nullptr; }
static void own__free_locale(const Locale *) {}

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
    std::vector<T> plain;
    std::vector<uint64_t> taken;
    size_t with = 0, without = 0;
    for (const T *p = format; *p;) {
        plain.push_back(*p);
        if (*p++ != '%') continue;
        if (*p == '%') { plain.push_back(*p++); continue; }
        const size_t value = place_in(p);
        ++(value ? with : without);
        for (bool done = false; *p && !done;) {
            const T c = *p++;
            plain.push_back(c);
            if (const size_t n = c == '*' ? place_in(p) : 0) taken.push_back(rest[n - 1]);
            done = c > 0 && c < 128 && std::strchr("cCdiouxXeEfFgGaAnpsSZ", c);
        }
        if (value) taken.push_back(rest[value - 1]);
    }
    if (with && without) return refused(EINVAL), -1;
    plain.push_back(0);
    if (with) format = plain.data(), rest = taken.data();
    return out && !(options & (ENDS_ONLY_WITH_ROOM | TELLS_LENGTH)) ? print_s(options, out, room, format, locale, rest) : print(options, out, room, format, locale, rest);
}
static int own_wmemcpy_s(WCHAR *out, size_t room, const WCHAR *from, size_t count)
{
    if (!count) return 0;
    if (!out || !from) return refused(EINVAL);
    if (count > room) return std::memset(out, 0, room * 2), refused(ERANGE);
    return std::memcpy(out, from, count * 2), 0;
}

// msvcrt's own names, with the arguments behind the format or in a va_list. Its swprintf and vswprintf take no room: the headers
// make those with one from _vsnwprintf or _vswprintf_c_l.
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
template <class T> static void raw_scprintf(Cpu64 *c) { answer(c, count_old(text_at<T>(c, 0), rest_at(c, 1))); }
template <bool Sizes> static void raw_sscanf(Cpu64 *c) { answer(c, scan64(text_at<char>(c, 0), ~0ull >> 1, text_at<char>(c, 1), rest_at(c, 2), Sizes)); }
template <bool Sizes> static void raw_swscanf(Cpu64 *c) { answer(c, scan_wide(text_at<WCHAR>(c, 0), ~0ull >> 1, text_at<WCHAR>(c, 1), rest_at(c, 2), Sizes)); }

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
    OWN64(__stdio_common_vsscanf), OWN64(__stdio_common_vswscanf), BOTHRAW64("sprintf", "swprintf", raw_sprintf), FORMRAW64("_swprintf", raw_sprintf<WCHAR>), BOTHRAW64("_snprintf", "_snwprintf", raw_snprintf),
    BOTHRAW64("sprintf_s", "swprintf_s", raw_sprintf_s), BOTHRAW64("_snprintf_s", "_snwprintf_s", raw_snprintf_s), BOTHRAW64("_scprintf", "_scwprintf", raw_scprintf),
    BOTH64("vsprintf", "vswprintf", vsprintf_old), FORM64("_vswprintf", vsprintf_old<WCHAR>), BOTH64("_vsnprintf", "_vsnwprintf", vsnprintf_old), BOTH64("vsprintf_s", "vswprintf_s", vsprintf_s_old),
    BOTH64("_vsnprintf_s", "_vsnwprintf_s", vsnprintf_s_old), BOTH64("_vscprintf", "_vscwprintf", count_old),
    FORMRAW64("sscanf", raw_sscanf<false>), FORMRAW64("sscanf_s", raw_sscanf<true>), FORMRAW64("swscanf", raw_swscanf<false>),
    FORMRAW64("swscanf_s", raw_swscanf<true>), OWN64(strerror), OWN64(strerror_s), OWN64(strxfrm), OWN64(_gcvt), OWN64(wmemcpy_s),
    BOTH64("__stdio_common_vsprintf_p", "__stdio_common_vswprintf_p", print_places), OWN64(_wcreate_locale),
    // With a locale.
    BOTH64("_stricmp_l", "_wcsicmp_l", compare_fold), BOTH64("_strnicmp_l", "_wcsnicmp_l", compare_fold_part), BOTH64("_strcoll_l", "_wcscoll_l", compare),
    BOTH64("_stricoll_l", "_wcsicoll_l", compare_fold), BOTH64("_strlwr_l", "_wcslwr_l", lowered), BOTH64("_strupr_l", "_wcsupr_l", raised),
    FORM64("_strxfrm_l", own_strxfrm), FORM64("_wcsxfrm_l", own_wcsxfrm), FORM64("_mbtowc_l", own_mbtowc), FORM64("_wctomb_l", own_wctomb), FORM64("_wctomb_s_l", own_wctomb_s),
    FORM64("_mbstowcs_l", own_mbstowcs), FORM64("_wcstombs_l", own_wcstombs), FORM64("_mbstowcs_s_l", converted_s<WCHAR, char>), FORM64("_wcstombs_s_l", converted_s<char, WCHAR>),
    FORM64("_strtod_l", real_number<double, char>), FORM64("_wcstod_l", real_number<double, WCHAR>), FORM64("_strtof_l", real_number<float, char>),
    FORM64("_wcstof_l", real_number<float, WCHAR>), BOTH64("_atof_l", "_wtof_l", plain_real), PLAIN64("_atoi_l", "_wtoi_l", int), PLAIN64("_atoi64_l", "_wtoi64_l", int64_t),
    NUMBER64("_strtol_l", "_wcstol_l", int), NUMBER64("_strtoul_l", "_wcstoul_l", unsigned), NUMBER64("_strtoll_l", "_wcstoll_l", int64_t),
    NUMBER64("_strtoull_l", "_wcstoull_l", uint64_t), NUMBER64("_strtoi64_l", "_wcstoi64_l", int64_t), NUMBER64("_strtoui64_l", "_wcstoui64_l", uint64_t),
    KIND64("_isalpha_l", "_iswalpha_l", ALPHA), KIND64("_isupper_l", "_iswupper_l", UPPER), KIND64("_islower_l", "_iswlower_l", LOWER), KIND64("_isdigit_l", "_iswdigit_l", DIGIT),
    KIND64("_isxdigit_l", "_iswxdigit_l", HEX), KIND64("_isspace_l", "_iswspace_l", SPACE), KIND64("_ispunct_l", "_iswpunct_l", PUNCT), KIND64("_iscntrl_l", "_iswcntrl_l", CONTROL),
    KIND64("_isalnum_l", "_iswalnum_l", ALPHA | DIGIT), KIND64("_isgraph_l", "_iswgraph_l", ALPHA | DIGIT | PUNCT),
    KIND64("_isprint_l", "_iswprint_l", ALPHA | DIGIT | PUNCT | BLANK), KIND64("_isblank_l", "_iswblank_l", BLANK), FORM64("_isctype_l", own__isctype),
    FORM64("_iswctype_l", own_iswctype), FORM64("_tolower_l", own_tolower), FORM64("_toupper_l", own_toupper), FORM64("_towlower_l", own_towlower), FORM64("_towupper_l", own_towupper),
    // By letters that could have two bytes.
    FORM64("_mbschr", letter_found), FORM64("_mbsrchr", letter_found_last), FORM64("_mbsstr", letters_found), FORM64("_mbspbrk", any_letter), FORM64("_mbsspn", letter_span<true>),
    FORM64("_mbscspn", letter_span<false>), FORM64("_mbscmp", compare<char>), FORM64("_mbscoll", compare<char>), FORM64("_mbsicmp", letters_fold),
    FORM64("_mbsncmp", letters_compared), FORM64("_mbsnbcmp", compare_part<char>), FORM64("_mbsnicmp", letters_fold_part), FORM64("_mbsnbicmp", letter_bytes_fold),
    FORM64("_mbslwr", letters_lowered), FORM64("_mbsupr", letters_raised), FORM64("_mbslen", letter_count), FORM64("_mbsdup", duplicate<char>), OWN64(_mbsinc), OWN64(_mbsdec),
    FORM64("_mbsncpy", letters_copied), FORM64("_mbsncat", letters_joined), FORM64("_mbsnbcat", letter_bytes_joined), FORM64("_mbstok", next_letters), FORM64("_mbsrev", letters_turned),
    FORM64("_mbstrlen", letter_count), OWN64(_mbsnextc), OWN64(_mbbtype), OWN64(_ismbbtrail), OWN64(_mbclen), OWN64(mblen), OWN64(_getmbcp), OWN64(_setmbcp), {nullptr, nullptr, nullptr},
};
