// Text from formats and numbers, for wsprintf and the C libraries that a 64-bit program brings its formats to.
#include "format64.h"

#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>

std::string to_narrow64(const WCHAR *text, size_t count)
{
    std::string out(count * 2, 0);
    const int made = count ? WideCharToMultiByte(CP_ACP, 0, text, static_cast<int>(count), out.data(), static_cast<int>(out.size()), nullptr, nullptr) : 0;
    out.resize(static_cast<size_t>(made > 0 ? made : 0));
    return out;
}
std::u16string to_wide64(const char *text, size_t count)
{
    std::u16string out(count, 0);
    const int made = count ? MultiByteToWideChar(CP_ACP, 0, text, static_cast<int>(count), reinterpret_cast<WCHAR *>(out.data()), static_cast<int>(count)) : 0;
    out.resize(static_cast<size_t>(made > 0 ? made : 0));
    return out;
}

namespace {

template <class T> size_t length(const T *text, int most)
{
    size_t n = 0;
    while ((most < 0 || n < static_cast<size_t>(most)) && text[n]) ++n;
    return n;
}
void add(std::string &out, const char *text, int most) { out.append(text, length(text, most)); }
void add(std::string &out, const WCHAR *text, int most) { out += to_narrow64(text, length(text, most)); }
void add(std::u16string &out, const char *text, int most) { out += to_wide64(text, length(text, most)); }
void add(std::u16string &out, const WCHAR *text, int most) { out.append(reinterpret_cast<const char16_t *>(text), length(text, most)); }

struct Spec {
    char flags[8] = "";
    int width = 0, precision = -1, size = 4;
    int wide = -1; // for text: 1 wide, 0 not, -1 as the function is
    char kind = 0;
};

std::string number(const Spec &s, uint64_t bits, uint64_t options)
{
    char format[40], text[512];
    int made = 0;
    const char precision = s.precision >= 0 ? '.' : 0;
    char dot[12] = "";
    if (precision) std::snprintf(dot, sizeof dot, ".%d", s.precision);
    if (std::strchr("diuxXo", s.kind)) {
        const bool is_signed = s.kind == 'd' || s.kind == 'i';
        if (s.size < 8) bits = is_signed ? static_cast<uint64_t>(static_cast<int64_t>(bits << (64 - 8 * s.size)) >> (64 - 8 * s.size)) : bits & ((1ull << 8 * s.size) - 1);
        std::snprintf(format, sizeof format, "%%%s*%sll%c", s.flags, dot, s.kind);
        made = std::snprintf(text, sizeof text, format, s.width, static_cast<unsigned long long>(bits));
    } else {
        double value;
        std::memcpy(&value, &bits, sizeof value);
        if (std::isnan(value)) {
            std::string out = bits >> 63 ? bits << 13 ? "-nan" : "-nan(ind)" : std::strchr(s.flags, '+') ? "+nan" : "nan";
            if (static_cast<int>(out.size()) < s.width) out.insert(std::strchr(s.flags, '-') ? out.size() : 0, static_cast<size_t>(s.width) - out.size(), ' ');
            return out;
        }
        std::snprintf(format, sizeof format, "%%%s*%s%c", s.flags, dot, s.kind);
        made = std::snprintf(text, sizeof text, format, s.width, value);
        if (made >= static_cast<int>(sizeof text)) { // a very large number, or very many digits
            std::string big(static_cast<size_t>(made), 0);
            std::snprintf(big.data(), big.size() + 1, format, s.width, value);
            return big;
        }
        char *e = options & FORMAT_THREE_DIGITS ? std::strpbrk(text, "eE") : nullptr;
        if (e && e[1] && e[2] && e[3] && (!e[4] || e[4] == ' ')) return std::string(text, e + 2) + '0' + (e + 2);
    }
    return std::string(text, static_cast<size_t>(made));
}

template <class Text, class Ch> Text formatted(const Ch *f, const uint64_t *next, uint64_t options)
{
    Text out;
    const bool function_is_wide = sizeof(Ch) == 2;
    for (; *f; ++f) {
        if (*f != '%') { out += static_cast<typename Text::value_type>(*f); continue; }
        Spec s;
        size_t flags = 0;
        for (++f; *f && std::strchr("-+ #0", static_cast<char>(*f)) && *f < 128; ++f)
            if (flags < 6 && !std::strchr(s.flags, static_cast<char>(*f))) s.flags[flags++] = static_cast<char>(*f);
        auto count = [&](int none) {
            if (*f == '*') return ++f, static_cast<int>(*next++);
            int n = none;
            for (; *f >= '0' && *f <= '9'; ++f) n = (n < 0 ? 0 : n) * 10 + (*f - '0');
            return n;
        };
        s.width = count(0);
        if (s.width < 0) {
            s.width = -s.width;
            if (!std::strchr(s.flags, '-')) s.flags[flags++] = '-';
        }
        if (*f == '.') ++f, s.precision = count(0);
        for (bool more = true; more;) {
            switch (*f) {
            case 'h': s.size = s.size == 2 ? 1 : 2, s.wide = 0; ++f; break;
            case 'l': s.size = f[1] == 'l' ? 8 : 4, s.wide = 1; f += f[1] == 'l' ? 2 : 1; break;
            case 'w': s.wide = 1; ++f; break;
            case 'L': ++f; break; // a long double is a double
            case 'z': case 'j': case 't': s.size = 8; ++f; break;
            case 'I':
                if (f[1] == '6' && f[2] == '4') s.size = 8, f += 3;
                else if (f[1] == '3' && f[2] == '2') s.size = 4, f += 3;
                else s.size = 8, ++f;
                break;
            default: more = false;
            }
        }
        if (!*f) break;
        s.kind = *f < 128 ? static_cast<char>(*f) : '?';
        Text part;
        switch (s.kind) {
        case 'd': case 'i': case 'u': case 'x': case 'X': case 'o': case 'e': case 'E': case 'f': case 'F': case 'g': case 'G': case 'a': case 'A':
            add(part, number(s, *next++, options).c_str(), -1);
            out += part;
            continue;
        case 'p': {
            Spec all;
            all.kind = 'X', all.size = 8, all.precision = 16, all.width = s.width;
            std::strcpy(all.flags, s.flags);
            add(part, number(all, *next++, options).c_str(), -1);
            out += part;
            continue;
        }
        case 'c': case 'C': case 's': case 'S': {
            const bool other = s.kind < 'a', same_as_function = !function_is_wide || (options & FORMAT_WIDE_IS_OTHER);
            const bool wide = s.wide >= 0 ? s.wide != 0 : (function_is_wide && same_as_function) != other;
            const uint64_t value = *next++;
            if (s.kind == 'c' || s.kind == 'C') {
                const WCHAR letter = static_cast<WCHAR>(value);
                const char small = static_cast<char>(value);
                if (sizeof(Ch) == 2 && wide) part += static_cast<typename Text::value_type>(letter);
                else if (sizeof(Ch) == 1 && !wide) part += static_cast<typename Text::value_type>(small);
                else if (wide) add(part, &letter, 1);
                else add(part, &small, 1);
            } else if (!value) add(part, "(null)", s.precision);
            else if (wide) add(part, reinterpret_cast<const WCHAR *>(value), s.precision);
            else add(part, reinterpret_cast<const char *>(value), s.precision);
            break;
        }
        case 'n': ++next; continue; // switched off in Microsoft's libraries too
        default: part += static_cast<typename Text::value_type>(*f); s.width = 0;
        }
        const size_t missing = static_cast<size_t>(s.width) > part.size() ? static_cast<size_t>(s.width) - part.size() : 0;
        const bool left = std::strchr(s.flags, '-') != nullptr;
        if (!left) out.append(missing, std::strchr(s.flags, '0') ? '0' : ' ');
        out += part;
        if (left) out.append(missing, ' ');
    }
    return out;
}

bool blank(char c) { return c == ' ' || (c >= '\t' && c <= '\r'); }

} // namespace

std::string format64(const char *format, const uint64_t *arguments, uint64_t options) { return formatted<std::string>(format, arguments, options); }
std::u16string format64(const WCHAR *format, const uint64_t *arguments, uint64_t options) { return formatted<std::u16string>(format, arguments, options); }

static int scan(const char *text, size_t room, const char *&p, const char *f, const uint64_t *next, bool sizes, bool wide, const char *&start)
{
    const std::string copy(text, strnlen(text, room));
    p = start = copy.c_str();
    int found = 0;
    for (; *f; ++f) {
        if (blank(*f)) {
            while (blank(*p)) ++p;
            continue;
        }
        if (*f != '%' || f[1] == '%') {
            if (*f == '%') ++f;
            if (*p != *f) return found || *p ? found : -1;
            ++p;
            continue;
        }
        const bool keep = *++f != '*';
        if (!keep) ++f;
        size_t width = 0, size = 4;
        for (; *f >= '0' && *f <= '9'; ++f) width = width * 10 + static_cast<size_t>(*f - '0');
        bool longer = false, broad = wide;
        for (;; ++f) {
            if (*f == 'h') size = size == 2 ? 1 : 2, broad = false;
            else if (*f == 'l') size = longer ? 8 : 4, longer = broad = true;
            else if (*f == 'L' || *f == 'z' || *f == 'j' || *f == 't') size = 8;
            else if (*f == 'I') {
                size = f[1] == '3' ? 4 : 8;
                if (f[1] == '6' || f[1] == '3') f += 2;
            } else if (*f == 'w') broad = true;
            else break;
        }
        if (!*f) break;
        if (*f == 'n') {
            if (keep) *reinterpret_cast<int *>(*next++) = static_cast<int>(p - start);
            continue;
        }
        if (*f != 'c' && *f != '[') while (blank(*p)) ++p;
        if (!*p) return found ? found : -1;
        const std::string part(p, width ? strnlen(p, width) : std::strlen(p));
        if (std::strchr("diuxXpo", *f)) {
            char *end;
            const int base = *f == 'i' ? 0 : *f == 'o' ? 8 : *f == 'd' || *f == 'u' ? 10 : 16;
            const uint64_t value = part[0] == '-' ? static_cast<uint64_t>(std::strtoll(part.c_str(), &end, base)) : std::strtoull(part.c_str(), &end, base);
            if (end == part.c_str()) return found;
            p += end - part.c_str();
            if (!keep) continue;
            std::memcpy(reinterpret_cast<void *>(*next++), &value, *f == 'p' ? 8 : size);
        } else if (std::strchr("eEfFgGaA", *f)) {
            char *end;
            const double value = std::strtod(part.c_str(), &end);
            if (end == part.c_str()) return found;
            p += end - part.c_str();
            if (!keep) continue;
            if (longer || size == 8) *reinterpret_cast<double *>(*next++) = value;
            else *reinterpret_cast<float *>(*next++) = static_cast<float>(value);
        } else {
            size_t count = 0;
            if (*f == 'c') count = width ? part.size() : 1;
            else if (*f == '[') {
                const bool not_these = *++f == '^';
                bool set[256] = {};
                if (not_these) ++f;
                for (const char *first = f; *f && (*f != ']' || f == first); ++f) {
                    auto low = static_cast<unsigned char>(*f), high = low;
                    if (f[1] == '-' && f[2] && f[2] != ']') high = static_cast<unsigned char>(f[2]), f += 2;
                    for (unsigned c = low; c <= high; ++c) set[c] = true;
                }
                while (count < part.size() && set[static_cast<unsigned char>(part[count])] != not_these) ++count;
                if (!count) return found;
                if (!*f) break;
            } else while (count < part.size() && !blank(part[count])) ++count;
            p += count;
            if (!keep) continue;
            if (broad) {
                const std::u16string text16 = to_wide64(part.data(), count);
                auto out = reinterpret_cast<char16_t *>(*next++);
                if (sizes && static_cast<uint32_t>(*next++) < text16.size() + (*f != 'c')) return *out = 0, found;
                std::memcpy(out, text16.data(), text16.size() * 2);
                if (*f != 'c') out[text16.size()] = 0;
                ++found;
                continue;
            }
            auto out = reinterpret_cast<char *>(*next++);
            if (sizes && static_cast<uint32_t>(*next++) < count + (*f != 'c')) return *out = 0, found;
            std::memcpy(out, part.data(), count);
            if (*f != 'c') out[count] = 0;
        }
        ++found;
    }
    return found;
}
int scan64(const char *text, size_t room, const char *format, const uint64_t *arguments, bool sizes, bool wide, size_t *read)
{
    const char *p = nullptr, *first = nullptr;
    const int found = scan(text, room, p, format, arguments, sizes, wide, first);
    if (read) *read = static_cast<size_t>(p - first);
    return found;
}
