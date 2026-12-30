// The text functions of Microsoft's C library, for 32-bit programs. What they do is in crt_text.h.
#include "bridge_crt.h"
#include "crt_format.h"

struct Slots32 {
    enum { POINTER = 4, COUNTS = 1 };
    Rest at;
    uint64_t small() { return *at++; }
    uint64_t large()
    {
        uint64_t value;
        std::memcpy(&value, at, sizeof value);
        return at += 2, value;
    }
    void *place() { return crt_place(*at++); }
};
std::string crt_format(const char *format, Rest rest, uint64_t options) { return formatted<std::string>(format, Slots32{rest}, options); }
std::u16string crt_format(const WCHAR *format, Rest rest, uint64_t options) { return formatted<std::u16string>(format, Slots32{rest}, options); }
int crt_scan(const char *text, size_t room, const char *format, Rest rest, bool sizes, bool wide, size_t *read)
{
    const char *p = nullptr, *first = nullptr;
    const int found = scan(text, room, p, format, Slots32{rest}, sizes, wide, first);
    if (read) *read = static_cast<size_t>(p - first);
    return found;
}

#include "crt_text.h"

// With the arguments behind the format.
template <class T> static T *place_at(const Cpu *c, size_t i) { return crt_place<T>(argument(c, i)); }
static size_t room_at(const Cpu *c, size_t i) { return Cdecl<size_t>(c->esp + 4 + 4 * static_cast<uint32_t>(i)).get(); }
static void answer(Cpu *c, int value) { crt_finish(c, static_cast<uint32_t>(value)); }
template <class T> static void raw_sprintf(Cpu *c) { answer(c, print<T>(FORMAT_OLD, place_at<T>(c, 0), 0x7fffffff, place_at<T>(c, 1), nullptr, crt_rest(c, 2))); }
template <class T> static void raw_snprintf(Cpu *c)
    { answer(c, print<T>(FORMAT_OLD | ENDS_ONLY_WITH_ROOM, place_at<T>(c, 0), room_at(c, 1), place_at<T>(c, 2), nullptr, crt_rest(c, 3))); }
template <class T> static void raw_sprintf_s(Cpu *c) { answer(c, print_s<T>(FORMAT_OLD, place_at<T>(c, 0), room_at(c, 1), place_at<T>(c, 2), nullptr, crt_rest(c, 3))); }
template <class T> static void raw_snprintf_s(Cpu *c)
    { answer(c, print_part_s<T>(FORMAT_OLD, place_at<T>(c, 0), room_at(c, 1), room_at(c, 2), place_at<T>(c, 3), nullptr, crt_rest(c, 4))); }
template <class T> static void raw_scprintf(Cpu *c) { answer(c, count_old<T>(place_at<T>(c, 0), crt_rest(c, 1))); }
template <bool Sizes> static void raw_sscanf(Cpu *c) { answer(c, crt_scan(place_at<char>(c, 0), ~0ull >> 1, place_at<char>(c, 1), crt_rest(c, 2), Sizes)); }
template <bool Sizes> static void raw_swscanf(Cpu *c) { answer(c, scan_wide(place_at<WCHAR>(c, 0), ~0ull >> 1, place_at<WCHAR>(c, 1), crt_rest(c, 2), Sizes)); }

// Text of one or two bytes a letter, in the program's page.
static unsigned own__mbsnextc(const uint8_t *text) { return letter_bytes(text) > 1 ? static_cast<unsigned>(text[0] << 8 | text[1]) : *text; }
static int own__mbbtype(uint8_t byte, int before)
{
    enum { SINGLE = 0, FIRST = 1, SECOND = 2, WRONG = -1 };
    if (before == FIRST) return byte >= 0x40 && byte != 0x7f && byte != 0xff ? SECOND : WRONG;
    return own___ismbblead(byte) ? FIRST : SINGLE;
}
static int own__ismbbtrail(unsigned c) { return kit_own_page() && kit_own_page()->leads[1] && c >= 0x40 && c < 0xff && c != 0x7f ? 8 : 0; } // _M2
static size_t own___strncnt(const char *text, size_t room) { return length_up_to(text, room); }
static size_t own__mbclen(const uint8_t *text) { return letter_bytes(text); }
static int own_mblen(const char *text, size_t room) { return !text || !*text ? 0 : room ? kit_letter_size(text, static_cast<int>(std::min<size_t>(room, 2))) : -1; }
static int own_isleadbyte(int c) { return own___ismbblead(static_cast<unsigned>(c)); }
static int own__getmbcp() { return kit_own_page() && kit_own_page()->leads[1] ? static_cast<int>(GetACP()) : 0; }
static int own__setmbcp(int) { return 0; }

// The table of letters, which programs read through a pointer.
uint32_t crt_letters()
{
    static uint32_t table;
    if (!table) {
        uint16_t kinds[258] = {}; // the first is for EOF
        for (int i = 0; i < 256; ++i) kinds[i + 1] = static_cast<uint16_t>(kind_of(i));
        table = guest_copy(kinds, sizeof kinds) + 2;
    }
    return table;
}
static void raw___pctype_func(Cpu *c) { crt_finish(c, crt_letters()); }
static void raw_localeconv(Cpu *c) // ten texts, eight small numbers, and since the library of 2015 the first texts again for wchar_t
{
    static uint32_t place;
    if (!place) {
        const WCHAR point[] = {'.', 0};
        const uint32_t none = crt_constant("", 1), dot = crt_constant(".", 2), wide_none = guest_copy(point + 1, 2), wide_dot = guest_copy(point, sizeof point);
        uint32_t words[20];
        std::fill(words, words + 10, none), std::fill(words + 10, words + 12, 0x7f7f7f7fu), std::fill(words + 12, words + 20, wide_none);
        words[0] = dot, words[12] = wide_dot;
        place = guest_copy(words, sizeof words);
    }
    crt_finish(c, place);
}

#define CRT_KIND(narrow, wide, kinds) CRT_AS(narrow, is_kind<kinds>), CRT_AS(wide, is_wide_kind<kinds>)
#define CRT_NUMBER(name, wide_name, type) CRT_AS(name, whole_number<type, char>), CRT_AS(wide_name, whole_number<type, WCHAR>)
#define CRT_PLAIN(name, wide_name, type) CRT_AS(name, plain_number<type, char>), CRT_AS(wide_name, plain_number<type, WCHAR>)
#define CRT_DIGITS(name, wide_name, type) CRT_AS(name, number_text<type, char>), CRT_AS(name "_s", number_text_s<type, char>), \
    CRT_AS(wide_name, number_text<type, WCHAR>), CRT_AS(wide_name "_s", number_text_s<type, WCHAR>)
#define CRT_RAW2(narrow, wide, function) {narrow, function<char>}, {wide, function<WCHAR>}
BRIDGE_TABLE(guest_bridge_crt_text) {
    CRT(mbtowc), CRT(wctomb), CRT(wctomb_s), CRT(btowc), CRT(wctob), CRT(wctype), CRT(iswctype), CRT(_memccpy), CRT(wcsxfrm), CRT(_strset),
    CRT_BOTH("strlen", "wcslen", text_length64), CRT_BOTH("strnlen", "wcsnlen", length_up_to), CRT_BOTH("strcpy", "wcscpy", copied), CRT_BOTH("strncpy", "wcsncpy", copied_part),
    CRT_BOTH("strcat", "wcscat", joined), CRT_BOTH("strncat", "wcsncat", joined_part), CRT_BOTH("strchr", "wcschr", find), CRT_BOTH("strrchr", "wcsrchr", find_last),
    CRT_BOTH("strstr", "wcsstr", find_text), CRT_BOTH("strpbrk", "wcspbrk", find_any), CRT_AS("strspn", span<char, true>), CRT_AS("wcsspn", span<WCHAR, true>),
    CRT_AS("strcspn", span<char, false>), CRT_AS("wcscspn", span<WCHAR, false>), CRT_BOTH("strtok", "wcstok", next_word), CRT_BOTH("strtok_s", "wcstok_s", word),
    CRT_BOTH("_strlwr", "_wcslwr", lowered), CRT_BOTH("_strupr", "_wcsupr", raised), CRT_BOTH("_strlwr_s", "_wcslwr_s", lowered_s), CRT_BOTH("_strupr_s", "_wcsupr_s", raised_s),
    CRT_BOTH("_strrev", "_wcsrev", turned), CRT_BOTH("_strdup", "_wcsdup", duplicate), CRT_BOTH("strcmp", "wcscmp", compare), CRT_BOTH("strcoll", "wcscoll", compare),
    CRT_BOTH("strncmp", "wcsncmp", compare_part), CRT_BOTH("_stricmp", "_wcsicmp", compare_fold), CRT_BOTH("_strcmpi", "_wcsicoll", compare_fold), CRT_AS("_stricoll", compare_fold<char>),
    CRT_BOTH("_strnicmp", "_wcsnicmp", compare_fold_part), CRT_BOTH("_strnicoll", "_wcsnicoll", compare_fold_part), CRT_BOTH("_strncoll", "_wcsncoll", compare_part),
    CRT_BOTH("strcpy_s", "wcscpy_s", copied_s), CRT_BOTH("strcat_s", "wcscat_s", joined_s), CRT_BOTH("strncpy_s", "wcsncpy_s", copied_part_s),
    CRT_BOTH("strncat_s", "wcsncat_s", joined_part_s), CRT(memchr),
    CRT_AS("_mbslen", letter_count), CRT_AS("_mbstrlen", letter_count), CRT_AS("_mbscpy", copied<char>), CRT_AS("_mbscat", joined<char>), CRT_AS("_mbsncpy", letters_copied),
    CRT_AS("_mbsnbcpy", copied_part<char>), CRT_AS("_mbsncat", letters_joined), CRT_AS("_mbsnbcat", letter_bytes_joined), CRT_AS("_mbschr", letter_found), CRT_AS("_mbsrchr", letter_found_last),
    CRT_AS("_mbsstr", letters_found), CRT_AS("_mbspbrk", any_letter), CRT_AS("_mbsspn", letter_span<true>), CRT_AS("_mbscspn", letter_span<false>), CRT_AS("_mbstok", next_letters),
    CRT_AS("_mbslwr", letters_lowered), CRT_AS("_mbsupr", letters_raised), CRT_AS("_mbscmp", compare<char>), CRT_AS("_mbscoll", compare<char>), CRT_AS("_mbsicmp", letters_fold),
    CRT_AS("_mbsncmp", letters_compared), CRT_AS("_mbsnbcmp", compare_part<char>), CRT_AS("_mbsnicmp", letters_fold_part), CRT_AS("_mbsnbicmp", letter_bytes_fold),
    CRT_AS("_mbsdup", duplicate<char>), CRT_AS("_mbsrev", letters_turned), CRT(_mbsinc), CRT(_mbsdec), CRT(_mbsnextc), CRT(_mbbtype), CRT(_mbclen), CRT(mblen), CRT(isleadbyte),
    CRT(_setmbcp), CRT(_getmbcp),
    CRT_KIND("isalpha", "iswalpha", ALPHA), CRT_KIND("isupper", "iswupper", UPPER), CRT_KIND("islower", "iswlower", LOWER), CRT_KIND("isdigit", "iswdigit", DIGIT),
    CRT_KIND("isxdigit", "iswxdigit", HEX), CRT_KIND("isspace", "iswspace", SPACE), CRT_KIND("ispunct", "iswpunct", PUNCT), CRT_KIND("iscntrl", "iswcntrl", CONTROL),
    CRT_KIND("isalnum", "iswalnum", ALPHA | DIGIT), CRT_KIND("isgraph", "iswgraph", ALPHA | DIGIT | PUNCT), CRT_KIND("isprint", "iswprint", ALPHA | DIGIT | PUNCT | BLANK),
    CRT(tolower), CRT(toupper), CRT(towlower), CRT(towupper), CRT_AS("_tolower", own_tolower), CRT_AS("_toupper", own_toupper), CRT(_isctype),
    CRT_AS("_ismbblead", own___ismbblead), CRT(_ismbbtrail), {"__pctype_func", raw___pctype_func}, CRT(setlocale), CRT(_wsetlocale), {"localeconv", raw_localeconv},
    CRT(wcstombs), CRT(mbstowcs), CRT_AS("wcstombs_s", converted_s<char, WCHAR>), CRT_AS("mbstowcs_s", converted_s<WCHAR, char>),
    CRT_PLAIN("atoi", "_wtoi", int), CRT_PLAIN("atol", "_wtol", int), CRT_PLAIN("_atoi64", "_wtoi64", int64_t), CRT_BOTH("atof", "_wtof", plain_real),
    CRT_NUMBER("strtol", "wcstol", int), CRT_NUMBER("strtoul", "wcstoul", unsigned), CRT_NUMBER("_strtoi64", "_wcstoi64", int64_t), CRT_NUMBER("_strtoui64", "_wcstoui64", uint64_t),
    CRT_AS("strtod", real_number<double, char>), CRT_AS("wcstod", real_number<double, WCHAR>),
    CRT_DIGITS("_itoa", "_itow", int), CRT_DIGITS("_ltoa", "_ltow", int), CRT_DIGITS("_ultoa", "_ultow", unsigned), CRT_DIGITS("_i64toa", "_i64tow", int64_t),
    CRT_DIGITS("_ui64toa", "_ui64tow", uint64_t),
    CRT_RAW2("sprintf", "swprintf", raw_sprintf), CRT_RAW2("_snprintf", "_snwprintf", raw_snprintf), CRT_RAW2("sprintf_s", "swprintf_s", raw_sprintf_s),
    CRT_RAW2("_snprintf_s", "_snwprintf_s", raw_snprintf_s), CRT_RAW2("_scprintf", "_scwprintf", raw_scprintf), {"_swprintf", raw_sprintf<WCHAR>},
    CRT_BOTH("vsprintf", "vswprintf", vsprintf_old), CRT_BOTH("_vsnprintf", "_vsnwprintf", vsnprintf_old), CRT_BOTH("vsprintf_s", "vswprintf_s", vsprintf_s_old),
    CRT_BOTH("_vsnprintf_s", "_vsnwprintf_s", vsnprintf_s_old), CRT_BOTH("_vscprintf", "_vscwprintf", count_old), CRT_AS("_vswprintf", vsprintf_old<WCHAR>),
    {"sscanf", raw_sscanf<false>}, {"sscanf_s", raw_sscanf<true>}, {"swscanf", raw_swscanf<false>}, {"swscanf_s", raw_swscanf<true>},
    // The newer library's.
    CRT_BOTH("__stdio_common_vsprintf", "__stdio_common_vswprintf", print), CRT_BOTH("__stdio_common_vsprintf_s", "__stdio_common_vswprintf_s", print_s),
    CRT_BOTH("__stdio_common_vsnprintf_s", "__stdio_common_vsnwprintf_s", print_part_s), CRT_BOTH("__stdio_common_vsprintf_p", "__stdio_common_vswprintf_p", print),
    CRT(__stdio_common_vsscanf), CRT(__stdio_common_vswscanf), CRT(__strncnt), CRT(mbrtowc), CRT(mbrlen), CRT(mbsrtowcs), CRT(wcrtomb), CRT(wcrtomb_s),
    CRT_KIND("isblank", "iswblank", BLANK), CRT_PLAIN("atoll", "_wtoll", int64_t), CRT_NUMBER("strtoll", "wcstoll", int64_t), CRT_NUMBER("strtoull", "wcstoull", uint64_t),
    CRT_AS("strtof", real_number<float, char>), CRT_AS("wcstof", real_number<float, WCHAR>), CRT_AS("strtold", real_number<double, char>), CRT_AS("wcstold", real_number<double, WCHAR>),
    CRT(_gcvt),
    // With a locale behind the other arguments, which says nothing here.
    CRT_BOTH("_stricmp_l", "_wcsicmp_l", compare_fold), CRT_BOTH("_strnicmp_l", "_wcsnicmp_l", compare_fold_part), CRT_BOTH("_strcoll_l", "_wcscoll_l", compare),
    CRT_BOTH("_strlwr_l", "_wcslwr_l", lowered), CRT_BOTH("_strupr_l", "_wcsupr_l", raised), CRT_AS("_strtod_l", real_number<double, char>), CRT_AS("_wcstod_l", real_number<double, WCHAR>),
    CRT_AS("_strtof_l", real_number<float, char>), CRT_AS("_wcstof_l", real_number<float, WCHAR>), CRT_NUMBER("_strtol_l", "_wcstol_l", int), CRT_NUMBER("_strtoul_l", "_wcstoul_l", unsigned),
    CRT_NUMBER("_strtoi64_l", "_wcstoi64_l", int64_t), CRT_NUMBER("_strtoui64_l", "_wcstoui64_l", uint64_t), CRT_BOTH("_atof_l", "_wtof_l", plain_real),
    CRT_AS("_tolower_l", own_tolower), CRT_AS("_toupper_l", own_toupper), CRT_AS("_towlower_l", own_towlower), CRT_AS("_towupper_l", own_towupper), CRT_AS("_isctype_l", own__isctype),
    CRT_KIND("_isalpha_l", "_iswalpha_l", ALPHA), CRT_KIND("_isupper_l", "_iswupper_l", UPPER), CRT_KIND("_islower_l", "_iswlower_l", LOWER), CRT_KIND("_isdigit_l", "_iswdigit_l", DIGIT),
    CRT_KIND("_isxdigit_l", "_iswxdigit_l", HEX), CRT_KIND("_isspace_l", "_iswspace_l", SPACE), CRT_KIND("_isalnum_l", "_iswalnum_l", ALPHA | DIGIT), CRT_KIND("_isprint_l", "_iswprint_l", ALPHA | DIGIT | PUNCT | BLANK),
    CRT(strerror), CRT(strerror_s), CRT(strxfrm), {nullptr, nullptr},
};
