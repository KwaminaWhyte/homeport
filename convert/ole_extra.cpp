// DECIMAL and DATE conversions and IDispatch default-property calls for the COM bridges.
#include "bridge.h"

#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <utility>
#include <vector>

namespace {

const HRESULT X_E_INVALIDARG = static_cast<HRESULT>(0x80070057u);
const HRESULT X_DISP_E_TYPEMISMATCH = static_cast<HRESULT>(0x80020005u);
const HRESULT X_DISP_E_BADVARTYPE = static_cast<HRESULT>(0x80020008u);
const HRESULT X_DISP_E_OVERFLOW = static_cast<HRESULT>(0x8002000Au);

using u128 = unsigned __int128;
const u128 DECIMAL_MAX = (u128{1} << 96) - 1;

u128 pow10(unsigned n)
{
    u128 value = 1;
    while (n--) value *= 10;
    return value;
}

struct Dec {
    uint64_t lo = 0;
    uint32_t hi = 0;
    uint8_t scale = 0;
    bool negative = false;
};

u128 dec_magnitude(const Dec &d) { return (u128(d.hi) << 64) | d.lo; }
void dec_write(const Dec &d, uint8_t out[16])
{
    std::memset(out, 0, 16);
    out[2] = d.scale;
    out[3] = d.negative ? 0x80 : 0;
    uint32_t hi = d.hi;
    uint64_t lo = d.lo;
    std::memcpy(out + 4, &hi, 4);
    std::memcpy(out + 8, &lo, 8);
}
Dec dec_make(u128 magnitude, uint8_t scale, bool negative)
{
    Dec d;
    d.lo = static_cast<uint64_t>(magnitude);
    d.hi = static_cast<uint32_t>(magnitude >> 64);
    d.scale = scale;
    d.negative = negative && magnitude != 0;
    return d;
}

bool parse_digits(const std::string &text, size_t &i, unsigned &value, unsigned limit)
{
    unsigned digits = 0;
    value = 0;
    while (i < text.size() && text[i] >= '0' && text[i] <= '9') {
        if (digits >= limit) return false;
        value = value * 10 + static_cast<unsigned>(text[i] - '0');
        ++digits;
        ++i;
    }
    return digits != 0;
}
void trim_text(std::string &text)
{
    size_t begin = 0, end = text.size();
    while (begin < end && static_cast<unsigned char>(text[begin]) <= ' ') ++begin;
    while (end > begin && static_cast<unsigned char>(text[end - 1]) <= ' ') --end;
    text = text.substr(begin, end - begin);
}

// Parses a decimal number from ASCII: sign, digits, one decimal point, optional exponent.
// decimal_separator is accepted in addition to '.'. Returns S_OK, TYPEMISMATCH or OVERFLOW.
HRESULT dec_from_ascii(const std::string &raw, char decimal_separator, uint8_t out[16])
{
    std::string text = raw;
    trim_text(text);
    if (text.empty()) return X_DISP_E_TYPEMISMATCH;
    size_t i = 0;
    bool negative = false;
    if (text[i] == '+' || text[i] == '-') {
        negative = text[i] == '-';
        ++i;
    }
    std::string digits;
    bool any_digit = false, seen_point = false;
    size_t fraction_digits = 0;
    while (i < text.size()) {
        char ch = text[i];
        if (ch >= '0' && ch <= '9') {
            digits += ch;
            any_digit = true;
            if (seen_point) ++fraction_digits;
            ++i;
        } else if (!seen_point && (ch == '.' || (decimal_separator && ch == decimal_separator))) {
            seen_point = true;
            ++i;
        } else {
            break;
        }
    }
    if (!any_digit) return X_DISP_E_TYPEMISMATCH;
    long exponent = 0;
    if (i < text.size() && (text[i] == 'e' || text[i] == 'E')) {
        ++i;
        bool exp_negative = false;
        if (i < text.size() && (text[i] == '+' || text[i] == '-')) {
            exp_negative = text[i] == '-';
            ++i;
        }
        if (i >= text.size()) return X_DISP_E_TYPEMISMATCH;
        int exp_digits = 0;
        while (i < text.size() && text[i] >= '0' && text[i] <= '9') {
            if (exponent < 100000) exponent = exponent * 10 + (text[i] - '0');
            ++i;
            ++exp_digits;
        }
        if (!exp_digits) return X_DISP_E_TYPEMISMATCH;
        if (exp_negative) exponent = -exponent;
    }
    if (i != text.size()) return X_DISP_E_TYPEMISMATCH;

    while (digits.size() > 1 && digits.front() == '0') digits.erase(digits.begin());
    bool all_zero = true;
    for (char ch : digits) if (ch != '0') { all_zero = false; break; }
    long scale = static_cast<long>(fraction_digits) - exponent;
    if (all_zero) {
        if (scale < 0) scale = 0;
        if (scale > 28) scale = 28;
        dec_write(dec_make(0, static_cast<uint8_t>(scale), false), out);
        return S_OK;
    }
    if (scale < 0) {
        long zeros = -scale;
        if (zeros > 30 || static_cast<long>(digits.size()) + zeros > 29) return X_DISP_E_OVERFLOW;
        digits.append(static_cast<size_t>(zeros), '0');
        scale = 0;
    } else if (scale > 28) {
        long drop = scale - 28;
        std::string padded = digits;
        if (static_cast<long>(padded.size()) <= drop) padded.insert(0, static_cast<size_t>(drop + 1 - padded.size()), '0');
        std::string quotient = padded.substr(0, padded.size() - static_cast<size_t>(drop));
        std::string remainder = padded.substr(padded.size() - static_cast<size_t>(drop));
        bool round_up = false;
        if (drop <= 100000) {
            if (remainder[0] > '5') round_up = true;
            else if (remainder[0] == '5') {
                bool rest_zero = true;
                for (size_t k = 1; k < remainder.size(); ++k) if (remainder[k] != '0') { rest_zero = false; break; }
                if (!rest_zero) round_up = true;
                else {
                    char last = quotient.back();
                    round_up = ((last - '0') & 1) != 0;
                }
            }
        }
        if (round_up) {
            size_t at = quotient.size();
            while (at && quotient[at - 1] == '9') { quotient[at - 1] = '0'; --at; }
            if (!at) quotient.insert(quotient.begin(), '1');
            else quotient[at - 1] = static_cast<char>(quotient[at - 1] + 1);
        }
        size_t first = quotient.find_first_not_of('0');
        digits = first == std::string::npos ? "0" : quotient.substr(first);
        scale = 28;
        if (digits == "0") {
            dec_write(dec_make(0, 28, false), out);
            return S_OK;
        }
    }
    if (digits.size() > 29) return X_DISP_E_OVERFLOW;
    u128 magnitude = 0;
    for (char ch : digits) {
        magnitude = magnitude * 10 + static_cast<unsigned>(ch - '0');
        if (magnitude > DECIMAL_MAX) return X_DISP_E_OVERFLOW;
    }
    dec_write(dec_make(magnitude, static_cast<uint8_t>(scale), negative), out);
    return S_OK;
}

char parse_time(const std::string &token, unsigned *hour, unsigned *minute, unsigned *second, double *fraction)
{
    // Returns 0 on success, 1 bad syntax, 2 out of range.
    std::string text = token;
    trim_text(text);
    if (text.empty()) return 1;
    bool has_ampm = false, pm = false;
    auto strip_suffix = [&](const char *suffix, bool is_pm) {
        size_t n = std::strlen(suffix);
        if (text.size() >= n && text.compare(text.size() - n, n, suffix) == 0) {
            text.resize(text.size() - n);
            trim_text(text);
            has_ampm = true;
            pm = is_pm;
            return true;
        }
        return false;
    };
    if (!strip_suffix("a.m.", false)) {
        if (!strip_suffix("p.m.", true)) {
            if (!strip_suffix("am", false)) strip_suffix("pm", true);
        }
    }
    size_t i = 0;
    unsigned h = 0;
    if (!parse_digits(text, i, h, 3)) return 1;
    unsigned m = 0, s = 0;
    double frac = 0;
    if (i < text.size() && text[i] == ':') {
        ++i;
        if (!parse_digits(text, i, m, 2)) return 1;
        if (i < text.size() && text[i] == ':') {
            ++i;
            if (!parse_digits(text, i, s, 2)) return 1;
            if (i < text.size() && text[i] == '.') {
                ++i;
                size_t start = i;
                while (i < text.size() && text[i] >= '0' && text[i] <= '9') ++i;
                if (i == start) return 1;
                double place = 0.1;
                for (size_t k = start; k < i; ++k) {
                    frac += (text[k] - '0') * place;
                    place *= 0.1;
                }
            }
        }
    } else if (!has_ampm) {
        return 1;
    }
    if (i != text.size()) return 1;
    if (has_ampm) {
        if (h < 1 || h > 12) return 2;
        if (pm) { if (h != 12) h += 12; }
        else if (h == 12) h = 0;
    }
    if (h > 23 || m > 59 || s > 59) return 2;
    *hour = h, *minute = m, *second = s, *fraction = frac;
    return 0;
}

bool month_name(const std::string &word, unsigned *month)
{
    static const char *const names[] = {"january", "february", "march", "april", "may", "june", "july",
                                        "august", "september", "october", "november", "december"};
    for (unsigned i = 0; i < 12; ++i) {
        size_t n = std::strlen(names[i]);
        if (word.size() >= 3 && word.size() <= n && std::strncmp(word.c_str(), names[i], word.size()) == 0) {
            *month = i + 1;
            return true;
        }
    }
    return false;
}

bool parse_numeric_date(const std::string &text, bool month_first, unsigned *year, unsigned *month, unsigned *day)
{
    char separator = 0;
    for (char ch : text) {
        if (ch == '/' || ch == '.' || ch == '-') { separator = ch; break; }
    }
    if (!separator) return false;
    unsigned parts[3] = {}, count = 0;
    size_t start = 0;
    for (size_t i = 0; i <= text.size(); ++i) {
        if (i == text.size() || text[i] == separator) {
            if (i == start || count >= 3) return false;
            unsigned value = 0;
            for (size_t k = start; k < i; ++k) {
                if (text[k] < '0' || text[k] > '9') return false;
                value = value * 10 + static_cast<unsigned>(text[k] - '0');
                if (value > 999999) return false;
            }
            parts[count++] = value;
            start = i + 1;
        }
    }
    if (count != 3) return false;
    unsigned y, m, d;
    if (parts[0] >= 1000) {
        y = parts[0], m = parts[1], d = parts[2];
    } else if (month_first) {
        m = parts[0], d = parts[1], y = parts[2];
    } else {
        d = parts[0], m = parts[1], y = parts[2];
    }
    if (y < 100) y = y <= 29 ? 2000 + y : 1900 + y;
    if (m < 1 || m > 12 || d > 31 || y < 100 || y > 9999) return false;
    *year = y, *month = m, *day = d;
    return true;
}

bool parse_month_date(const std::string &text, unsigned *year, unsigned *month, unsigned *day)
{
    unsigned found_month = 0, numbers[4] = {}, count = 0;
    size_t i = 0;
    while (i < text.size()) {
        char ch = text[i];
        if (ch >= 'a' && ch <= 'z') {
            size_t start = i;
            while (i < text.size() && text[i] >= 'a' && text[i] <= 'z') ++i;
            std::string word = text.substr(start, i - start);
            unsigned value = 0;
            if (month_name(word, &value)) {
                if (found_month && found_month != value) return false;
                found_month = value;
            } else if (word != "st" && word != "nd" && word != "rd" && word != "th") {
                return false;
            }
        } else if (ch >= '0' && ch <= '9') {
            if (count >= 4) return false;
            unsigned value = 0, digits = 0;
            while (i < text.size() && text[i] >= '0' && text[i] <= '9') {
                if (digits >= 4) return false;
                value = value * 10 + static_cast<unsigned>(text[i] - '0');
                ++digits, ++i;
            }
            numbers[count++] = value;
        } else if (ch == ' ' || ch == ',' || ch == '-' || ch == '/') {
            ++i;
        } else {
            return false;
        }
    }
    if (!found_month || count != 2) return false;
    unsigned y, d;
    if (numbers[0] > 31) { y = numbers[0]; d = numbers[1]; }
    else { d = numbers[0]; y = numbers[1]; }
    if (y < 100) y = y <= 29 ? 2000 + y : 1900 + y;
    if (d > 31 || y < 100 || y > 9999) return false;
    *year = y, *month = found_month, *day = d;
    return true;
}

bool is_leap_year(int year) { return (year % 4 == 0 && year % 100 != 0) || year % 400 == 0; }
unsigned days_in_month(int year, unsigned month)
{
    static const unsigned days[] = {31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31};
    if (month < 1 || month > 12) return 0;
    if (month == 2 && is_leap_year(year)) return 29;
    return days[month - 1];
}
int64_t days_from_civil(int y, unsigned m, unsigned d)
{
    y -= m <= 2;
    int64_t era = (y >= 0 ? y : y - 399) / 400;
    unsigned yoe = static_cast<unsigned>(y - era * 400);
    unsigned doy = (153 * (m + (m > 2 ? -3 : 9)) + 2) / 5 + d - 1;
    unsigned doe = yoe * 365 + yoe / 4 - yoe / 100 + doy;
    return era * 146097 + static_cast<int64_t>(doe) - 719468;
}
void civil_from_days(int64_t z, int *y, unsigned *m, unsigned *d)
{
    z += 719468;
    int64_t era = (z >= 0 ? z : z - 146096) / 146097;
    unsigned doe = static_cast<unsigned>(z - era * 146097);
    unsigned yoe = (doe - doe / 1460 + doe / 36524 - doe / 146096) / 365;
    int year = static_cast<int>(yoe) + static_cast<int>(era) * 400;
    unsigned doy = doe - (365 * yoe + yoe / 4 - yoe / 100);
    unsigned mp = (5 * doy + 2) / 153;
    unsigned day = doy - (153 * mp + 2) / 5 + 1;
    unsigned month = mp + (mp < 10 ? 3 : -9);
    year += month <= 2;
    *y = year, *m = month, *d = day;
}
bool locale_month_first(uint32_t lcid)
{
    SYSTEMTIME sample = {};
    sample.wYear = 2001;
    sample.wMonth = 2;
    sample.wDay = 3;
    char text[64] = "";
    if (GetDateFormatA(lcid, 0, &sample, nullptr, text, static_cast<int>(sizeof text)) <= 0) return true;
    int first = 0;
    for (const char *p = text; *p >= '0' && *p <= '9'; ++p) first = first * 10 + (*p - '0');
    return first == 2;
}
} // namespace

uint32_t ole_resolve_lcid(uint32_t lcid)
{
    if (lcid == 0 || lcid == LOCALE_USER_DEFAULT || lcid == LOCALE_SYSTEM_DEFAULT || lcid == LOCALE_NEUTRAL)
        return static_cast<uint32_t>(GetThreadLocale());
    return lcid;
}

char ole_decimal_separator(uint32_t lcid)
{
    char text[16] = "";
    uint32_t resolved = ole_resolve_lcid(lcid);
    if (GetLocaleInfoA(resolved, LOCALE_SDECIMAL, text, static_cast<int>(sizeof text)) >= 1 && text[0])
        return text[0];
    return '.';
}

HRESULT ole_decimal_copy(uint64_t lo, uint32_t hi, uint8_t scale, bool negative, uint8_t out[16])
{
    if (scale > 28) return X_DISP_E_BADVARTYPE;
    Dec d;
    d.lo = lo, d.hi = hi, d.scale = scale, d.negative = negative;
    dec_write(d, out);
    return S_OK;
}
HRESULT ole_decimal_from_i64(int64_t value, uint8_t out[16])
{
    bool negative = value < 0;
    uint64_t magnitude = negative ? static_cast<uint64_t>(-(value + 1)) + 1 : static_cast<uint64_t>(value);
    dec_write(dec_make(magnitude, 0, negative), out);
    return S_OK;
}
HRESULT ole_decimal_from_u64(uint64_t value, uint8_t out[16])
{
    dec_write(dec_make(value, 0, false), out);
    return S_OK;
}
HRESULT ole_decimal_from_currency(int64_t value, uint8_t out[16])
{
    bool negative = value < 0;
    uint64_t magnitude = negative ? static_cast<uint64_t>(-(value + 1)) + 1 : static_cast<uint64_t>(value);
    dec_write(dec_make(magnitude, 4, negative), out);
    return S_OK;
}
HRESULT ole_decimal_from_real(double value, uint8_t out[16])
{
    if (!std::isfinite(value)) return X_DISP_E_OVERFLOW;
    if (value == 0.0) return ole_decimal_from_i64(0, out);
    char buffer[64];
    std::snprintf(buffer, sizeof buffer, "%.15g", value);
    return dec_from_ascii(buffer, '.', out);
}
HRESULT ole_decimal_from_string(const std::u16string &text, uint32_t lcid, uint8_t out[16])
{
    std::string ascii;
    ascii.reserve(text.size());
    for (char16_t ch : text) {
        if (ch > 0x7e) return X_DISP_E_TYPEMISMATCH;
        ascii += static_cast<char>(ch);
    }
    char separator = ole_decimal_separator(lcid);
    return dec_from_ascii(ascii, separator == '.' ? 0 : separator, out);
}

HRESULT ole_decimal_to_double(uint64_t lo, uint32_t hi, uint8_t scale, bool negative, double *out)
{
    if (scale > 28) return X_DISP_E_BADVARTYPE;
    double value = static_cast<double>(hi) * 18446744073709551616.0 + static_cast<double>(lo);
    if (scale) {
        static double powers[29];
        if (!powers[0]) {
            powers[0] = 1.0;
            for (int i = 1; i <= 28; ++i) powers[i] = powers[i - 1] * 10.0;
        }
        value /= powers[scale];
    }
    *out = negative ? -value : value;
    return S_OK;
}
HRESULT ole_decimal_to_integer(uint64_t lo, uint32_t hi, uint8_t scale, bool negative, unsigned bits, bool is_signed,
                               uint8_t *out)
{
    if (scale > 28) return X_DISP_E_BADVARTYPE;
    if (bits == 0 || bits > 64) return X_E_INVALIDARG;
    u128 magnitude = (u128(hi) << 64) | lo;
    u128 quotient = magnitude, remainder = 0, divisor = 1;
    if (scale) {
        divisor = pow10(scale);
        quotient = magnitude / divisor;
        remainder = magnitude % divisor;
    }
    if (scale && remainder) {
        u128 twice = remainder * 2;
        if (twice > divisor || (twice == divisor && (quotient & 1))) ++quotient;
    }
    if (is_signed) {
        u128 limit = u128{1} << (bits - 1);
        if (negative) {
            if (quotient > limit) return X_DISP_E_OVERFLOW;
            int64_t value = (bits == 64 && quotient == limit) ? INT64_MIN : -static_cast<int64_t>(quotient);
            uint64_t bytes = static_cast<uint64_t>(value);
            for (unsigned i = 0; i < (bits + 7) / 8; ++i) out[i] = static_cast<uint8_t>(bytes >> (8 * i));
        } else {
            if (quotient >= limit) return X_DISP_E_OVERFLOW;
            uint64_t bytes = static_cast<uint64_t>(quotient);
            for (unsigned i = 0; i < (bits + 7) / 8; ++i) out[i] = static_cast<uint8_t>(bytes >> (8 * i));
        }
        return S_OK;
    }
    if (negative && quotient != 0) return X_DISP_E_OVERFLOW;
    u128 limit = u128{1} << bits;
    if (bits == 64) limit = u128{1} << 64;
    if (quotient >= limit) return X_DISP_E_OVERFLOW;
    uint64_t bytes = static_cast<uint64_t>(quotient);
    for (unsigned i = 0; i < (bits + 7) / 8; ++i) out[i] = static_cast<uint8_t>(bytes >> (8 * i));
    return S_OK;
}
HRESULT ole_decimal_to_currency(uint64_t lo, uint32_t hi, uint8_t scale, bool negative, uint8_t *out)
{
    if (scale > 28) return X_DISP_E_BADVARTYPE;
    u128 magnitude = (u128(hi) << 64) | lo;
    u128 scaled;
    if (scale <= 4) {
        scaled = magnitude * pow10(4 - scale);
    } else {
        u128 divisor = pow10(scale - 4);
        scaled = magnitude / divisor;
        u128 remainder = magnitude % divisor;
        if (remainder) {
            u128 twice = remainder * 2;
            if (twice > divisor || (twice == divisor && (scaled & 1))) ++scaled;
        }
    }
    u128 limit = u128{1} << 63;
    int64_t value;
    if (negative) {
        if (scaled > limit) return X_DISP_E_OVERFLOW;
        value = scaled == limit ? INT64_MIN : -static_cast<int64_t>(scaled);
    } else {
        if (scaled >= limit) return X_DISP_E_OVERFLOW;
        value = static_cast<int64_t>(scaled);
    }
    uint64_t bytes = static_cast<uint64_t>(value);
    for (unsigned i = 0; i < 8; ++i) out[i] = static_cast<uint8_t>(bytes >> (8 * i));
    return S_OK;
}
std::string ole_decimal_to_string(uint64_t lo, uint32_t hi, uint8_t scale, bool negative, uint32_t lcid)
{
    if (scale > 28) scale = 28;
    u128 magnitude = (u128(hi) << 64) | lo;
    std::string digits;
    do {
        digits += static_cast<char>('0' + static_cast<unsigned>(magnitude % 10));
        magnitude /= 10;
    } while (magnitude);
    for (size_t i = 0, j = digits.size(); i < j - 1; ++i, --j) std::swap(digits[i], digits[j - 1]);
    bool nonzero = !(digits.size() == 1 && digits[0] == '0');
    if (static_cast<size_t>(scale) >= digits.size())
        digits.insert(0, static_cast<size_t>(scale) - digits.size() + 1, '0');
    std::string out;
    if (negative && nonzero) out += '-';
    if (!scale) {
        out += digits;
        return out;
    }
    size_t split = digits.size() - scale;
    out += digits.substr(0, split);
    std::string fraction = digits.substr(split);
    while (!fraction.empty() && fraction.back() == '0') fraction.pop_back();
    if (!fraction.empty()) {
        out += ole_decimal_separator(lcid);
        out += fraction;
    }
    return out;
}

HRESULT ole_date_to_string(double date, uint32_t lcid, std::string *out)
{
    if (!out) return X_E_INVALIDARG;
    if (!std::isfinite(date)) return X_DISP_E_OVERFLOW;
    if (date < -1000000.0 || date > 4000000.0) return X_DISP_E_OVERFLOW;
    int64_t day = static_cast<int64_t>(date);
    double fraction = date - static_cast<double>(day);
    if (fraction < 0) fraction = -fraction;
    int64_t seconds = static_cast<int64_t>(std::floor(fraction * 86400.0 + 0.5));
    if (seconds >= 86400) {
        seconds = 0;
        ++day;
    }
    int year = 0;
    unsigned month = 0, day_of_month = 0;
    civil_from_days(day - 25569, &year, &month, &day_of_month);
    if (year < 100 || year > 9999) return X_DISP_E_OVERFLOW;
    SYSTEMTIME st = {};
    st.wYear = static_cast<WORD>(year);
    st.wMonth = static_cast<WORD>(month);
    st.wDay = static_cast<WORD>(day_of_month);
    st.wHour = static_cast<WORD>(seconds / 3600);
    st.wMinute = static_cast<WORD>((seconds % 3600) / 60);
    st.wSecond = static_cast<WORD>(seconds % 60);
    uint32_t resolved = ole_resolve_lcid(lcid);
    char date_text[64] = "", time_text[64] = "";
    if (GetDateFormatA(resolved, 0, &st, nullptr, date_text, static_cast<int>(sizeof date_text)) <= 0)
        std::snprintf(date_text, sizeof date_text, "%u/%u/%04u", st.wMonth, st.wDay, st.wYear);
    if (GetTimeFormatA(resolved, 0, &st, nullptr, time_text, static_cast<int>(sizeof time_text)) <= 0) {
        unsigned hour = st.wHour % 12 ? st.wHour % 12 : 12;
        std::snprintf(time_text, sizeof time_text, "%u:%02u:%02u %s", hour, st.wMinute, st.wSecond,
                      st.wHour < 12 ? "AM" : "PM");
    }
    bool time_only = day == 0;
    bool date_only = seconds == 0;
    if (time_only) *out = time_text;
    else if (date_only) *out = date_text;
    else *out = std::string(date_text) + " " + time_text;
    return S_OK;
}

HRESULT ole_date_from_string(const std::u16string &raw, uint32_t lcid, double *out)
{
    if (!out) return X_E_INVALIDARG;
    std::string text;
    text.reserve(raw.size());
    for (char16_t ch : raw) {
        if (ch >= 'A' && ch <= 'Z') text += static_cast<char>(ch - 'A' + 'a');
        else if (ch > 0x7e) return X_DISP_E_TYPEMISMATCH;
        else text += static_cast<char>(ch);
    }
    trim_text(text);
    if (text.empty()) return X_DISP_E_TYPEMISMATCH;
    // Split off the time: a token with ':' (plus an optional am/pm token or suffix).
    std::vector<std::string> tokens;
    size_t start = 0;
    while (start < text.size()) {
        while (start < text.size() && (text[start] == ' ' || text[start] == ',')) ++start;
        size_t end = start;
        while (end < text.size() && text[end] != ' ' && text[end] != ',') ++end;
        if (end > start) tokens.push_back(text.substr(start, end - start));
        start = end;
    }
    // An ISO date-time may glue the time with 'T'.
    for (std::string &token : tokens) {
        size_t at = token.find('t');
        if (at != std::string::npos && token.find(':') != std::string::npos && at > 0) {
            std::string date_part = token.substr(0, at), time_part = token.substr(at + 1);
            token = time_part;
            tokens.insert(tokens.begin(), date_part);
            break;
        }
    }
    bool have_time = false;
    unsigned hour = 0, minute = 0, second = 0;
    double frac = 0;
    std::vector<std::string> date_tokens;
    for (size_t i = 0; i < tokens.size(); ++i) {
        const std::string &token = tokens[i];
        bool looks_time = token.find(':') != std::string::npos ||
                          ((token.size() >= 2 && (token.compare(token.size() - 2, 2, "am") == 0 ||
                                                  token.compare(token.size() - 2, 2, "pm") == 0)) &&
                           !have_time);
        if (looks_time && !have_time) {
            std::string combined = token;
            if (combined.find(':') == std::string::npos || combined.back() != 'm') {
                if (i + 1 < tokens.size() &&
                    (tokens[i + 1] == "am" || tokens[i + 1] == "pm" || tokens[i + 1] == "a.m." || tokens[i + 1] == "p.m.")) {
                    combined += tokens[i + 1];
                    ++i;
                }
            }
            char bad = parse_time(combined, &hour, &minute, &second, &frac);
            if (bad == 1) return X_DISP_E_TYPEMISMATCH;
            if (bad == 2) return X_DISP_E_OVERFLOW;
            have_time = true;
            continue;
        }
        if (token == "am" || token == "pm" || token == "a.m." || token == "p.m.") {
            if (!have_time || date_tokens.empty()) return X_DISP_E_TYPEMISMATCH;
            return X_DISP_E_TYPEMISMATCH;
        }
        date_tokens.push_back(token);
    }
    int year = 0, month = 0, day = 0;
    if (!date_tokens.empty()) {
        std::string date_text;
        for (const std::string &token : date_tokens) {
            if (!date_text.empty()) date_text += ' ';
            date_text += token;
        }
        trim_text(date_text);
        unsigned y = 0, m = 0, d = 0;
        bool parsed = parse_numeric_date(date_text, locale_month_first(ole_resolve_lcid(lcid)), &y, &m, &d);
        if (!parsed) parsed = parse_month_date(date_text, &y, &m, &d);
        if (!parsed) return X_DISP_E_TYPEMISMATCH;
        if (y < 100 || y > 9999) return X_DISP_E_OVERFLOW;
        if (d == 0) {
            if (m == 1) {
                if (y <= 100) return X_DISP_E_OVERFLOW;
                --y;
                m = 12;
            } else {
                --m;
            }
            d = days_in_month(static_cast<int>(y), m);
        }
        while (d > days_in_month(static_cast<int>(y), m)) {
            d -= days_in_month(static_cast<int>(y), m);
            if (++m > 12) {
                m = 1;
                if (++y > 9999) return X_DISP_E_OVERFLOW;
            }
        }
        year = static_cast<int>(y), month = static_cast<int>(m), day = static_cast<int>(d);
    }
    int64_t ole_days = 0;
    if (!date_tokens.empty()) ole_days = days_from_civil(year, static_cast<unsigned>(month), static_cast<unsigned>(day)) + 25569;
    double time_fraction = (hour * 3600.0 + minute * 60.0 + second + frac) / 86400.0;
    double result = ole_days < 0 ? static_cast<double>(ole_days) - time_fraction : static_cast<double>(ole_days) + time_fraction;
    *out = result;
    return S_OK;
}

bool ole_guest_readable(uint32_t at, uint32_t bytes)
{
    if (!bytes) return true;
    if (at < 0x10000) return false;
    if (static_cast<uint64_t>(at) + bytes - 1 > 0xffffffffull) return false;
    return guest_is_committed(at) && guest_is_committed(at + bytes - 1);
}

bool ole_guest_call_method(uint32_t object, unsigned slot, const uint32_t *args, int count, uint32_t *result)
{
    if (!object || count < 0 || count > 8 || slot > 64) return false;
    if (!ole_guest_readable(object, 4)) return false;
    uint32_t table = M32(object);
    if (!table || table > 0xffffffffu - slot * 4 || !ole_guest_readable(table + slot * 4, 4)) return false;
    uint32_t function = M32(table + slot * 4);
    if (!function) return false;
    size_t low = 0, high = guest_function_count;
    while (low < high) {
        size_t middle = (low + high) / 2;
        if (guest_functions[middle].address < function) low = middle + 1;
        else high = middle;
    }
    if (low == guest_function_count || guest_functions[low].address != function) return false;
    uint32_t argv[9] = {};
    argv[0] = object;
    for (int i = 0; i < count; ++i) argv[1 + i] = args ? args[i] : 0;
    uint32_t value = guest_callback(function, argv, 1 + count);
    if (result) *result = value;
    return true;
}

HRESULT ole_dispatch_default_value(uint32_t pdisp, uint32_t lcid, uint32_t result_addr)
{
    if (!pdisp) return X_DISP_E_BADVARTYPE;
    if (!result_addr || !ole_guest_readable(result_addr, 16)) return X_E_INVALIDARG;
    uint32_t scratch = guest_alloc(32);
    if (!scratch) return E_OUTOFMEMORY;
    std::memset(&M8(scratch), 0, 32);
    uint32_t resolved = ole_resolve_lcid(lcid);
    const uint32_t args[8] = {0 /* DISPID_VALUE */, scratch /* IID_NULL */, resolved, 2 /* DISPATCH_PROPERTYGET */,
                              scratch + 16 /* empty DISPPARAMS */, result_addr, 0, 0};
    uint32_t hret = 0;
    bool called = ole_guest_call_method(pdisp, 6, args, 8, &hret);
    guest_free(scratch);
    if (!called) return X_DISP_E_TYPEMISMATCH;
    HRESULT hr = static_cast<HRESULT>(hret);
    if (FAILED(hr)) {
        if (((static_cast<uint32_t>(hr) >> 16) & 0x1fffu) == 2u) return hr; // FACILITY_DISPATCH
        return X_DISP_E_TYPEMISMATCH;
    }
    return S_OK;
}
