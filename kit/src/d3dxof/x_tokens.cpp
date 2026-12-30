// What a .x file is made of, in its text and in its binary form.
#include "x_file.h"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdlib>
#include <cstring>
#include <limits>
#include <locale.h>
#ifdef __APPLE__
#include <xlocale.h>
#endif
#include <zlib.h>

namespace xfile {

namespace {

// MSZIP: blocks of at most 32 KB, each deflated with the one before it as its dictionary. Before the first is the size of the whole
// file, before each its size, then its packed size with the letters CK.
enum : size_t { HEADER = 16, BLOCK = 32768 };

uint32_t word(const uint8_t *at) { return at[0] | at[1] << 8; }

Problem inflate_all(const std::vector<uint8_t> &in, std::vector<uint8_t> &out)
{
    if (in.size() < HEADER + 4) return BAD_FILE;
    const size_t total = word(&in[HEADER]) | static_cast<size_t>(word(&in[HEADER + 2])) << 16;
    if (total < HEADER) return BAD_FILE;
    for (size_t at = HEADER + 4; out.size() < total - HEADER;) {
        if (in.size() - at < 6) return BAD_FILE;
        const size_t size = word(&in[at]), packed = word(&in[at + 2]);
        at += 4;
        if (!size || size > BLOCK || packed < 2 || packed > in.size() - at || in[at] != 'C' || in[at + 1] != 'K') return BAD_FILE;
        z_stream z = {};
        if (inflateInit2(&z, -15) != Z_OK) return BAD_MEMORY;
        const size_t before = out.size(), window = std::min<size_t>(before, BLOCK);
        out.resize(before + size);
        if (window) inflateSetDictionary(&z, &out[before - window], static_cast<uInt>(window));
        z.next_in = const_cast<Bytef *>(&in[at] + 2), z.avail_in = static_cast<uInt>(packed - 2);
        z.next_out = &out[before], z.avail_out = static_cast<uInt>(size);
        const int result = inflate(&z, Z_FINISH);
        inflateEnd(&z);
        if (result != Z_STREAM_END || z.avail_out) return BAD_FILE;
        at += packed;
    }
    return FINE;
}

// A text that names a GUID: five groups of hexadecimal digits.
bool read_id(std::string_view text, Id &out)
{
    static constexpr struct { int digits, first; bool turned; } GROUPS[] = {{8, 0, true}, {4, 4, true}, {4, 6, true}, {4, 8, false}, {12, 10, false}};
    size_t at = 0;
    const auto skip = [&] { while (at < text.size() && std::isspace(static_cast<uint8_t>(text[at]))) ++at; };
    for (const auto &group : GROUPS) {
        uint64_t value = 0;
        int digits = 0;
        for (skip(); at < text.size() && std::isxdigit(static_cast<uint8_t>(text[at])); ++at, ++digits) {
            const int c = std::tolower(static_cast<uint8_t>(text[at]));
            value = value << 4 | static_cast<uint64_t>(c <= '9' ? c - '0' : c - 'a' + 10);
        }
        skip();
        if (!digits || digits > group.digits) return false;
        if (&group != &GROUPS[4] && (at >= text.size() || text[at++] != '-')) return false;
        const int bytes = group.digits / 2;
        for (int i = 0; i < bytes; ++i) out[static_cast<size_t>(group.first + i)] = static_cast<uint8_t>(value >> 8 * (group.turned ? i : bytes - 1 - i));
    }
    return at == text.size();
}

// A whole word is a number, or it is a name. Names may start with a digit.
bool read_number(std::string_view text, Token &out)
{
    size_t at = text[0] == '-' || text[0] == '+' ? 1 : 0, digits = 0;
    int64_t value = 0;
    for (; at + digits < text.size() && std::isdigit(static_cast<uint8_t>(text[at + digits])); ++digits) {
        if (digits < 18) value = value * 10 + (text[at + digits] - '0');
    }
    if (digits && digits <= 18 && at + digits == text.size()) {
        out.kind = Token::INTEGER, out.integer = text[0] == '-' ? -value : value;
        return true;
    }
    if (!digits && (at >= text.size() || text[at] != '.')) return false;
    const size_t odd = text.find('#');
    if (odd != std::string_view::npos) { // 1.#QNAN0, -1.#IND00 and 1.#INF00, as Microsoft's printf writes them
        const std::string_view what = text.substr(odd + 1);
        if (odd + 1 < 3 || text[odd - 1] != '.') return false;
        const bool endless = what.substr(0, 3) == "INF";
        if (!endless && what.substr(0, 3) != "IND" && what.substr(0, 4) != "QNAN" && what.substr(0, 4) != "SNAN") return false;
        out.kind = Token::REAL, out.real = endless ? std::numeric_limits<double>::infinity() : std::numeric_limits<double>::quiet_NaN();
        if (text[0] == '-') out.real = -out.real;
        return true;
    }
    for (char c : text) if (!std::isdigit(static_cast<uint8_t>(c)) && !std::strchr("+-.eE", c)) return false; // strtod knows more than that
    static const locale_t plain = newlocale(LC_ALL_MASK, "C", nullptr); // the program may have chosen one with decimal commas
    char *end = nullptr;
    const double real = strtod_l(text.data(), &end, plain); // what comes after the word ends it, and after the file is a zero
    if (end != text.data() + text.size()) return false;
    out.kind = Token::REAL, out.real = real;
    return true;
}

} // namespace

Problem unpack(std::vector<uint8_t> &bytes, Header &header)
{
    if (bytes.size() < HEADER || std::memcmp(bytes.data(), "xof ", 4)) return BAD_FILE_TYPE;
    const std::string_view all(reinterpret_cast<const char *>(bytes.data()), HEADER), version = all.substr(4, 4), format = all.substr(8, 4), floats = all.substr(12, 4);
    if (version != "0302" && version != "0303") return BAD_VERSION;
    if (format == "com ") return BAD_COMPRESSION; // an older way that nothing writes any more
    const bool packed = format == "tzip" || format == "bzip";
    if (!packed && format != "txt " && format != "bin ") return BAD_FILE_TYPE;
    if (floats != "0032" && floats != "0064") return BAD_FLOAT_SIZE;
    header = {format[0] == 'b', floats == "0064"};
    std::vector<uint8_t> rest;
    if (packed) {
        if (Problem problem = inflate_all(bytes, rest)) return problem;
    } else rest.assign(bytes.begin() + HEADER, bytes.end());
    rest.push_back(0); // so that a number at the very end ends
    bytes = std::move(rest);
    return FINE;
}

Token Tokens::text()
{
    const auto left = [&] { return std::string_view(reinterpret_cast<const char *>(at_), static_cast<size_t>(end_ - at_)); };
    for (;;) {
        while (at_ < end_ && (std::isspace(*at_) || !*at_)) ++at_;
        if (at_ == end_) return {};
        if (*at_ != '#' && left().substr(0, 2) != "//") break;
        while (at_ < end_ && *at_ != '\n' && *at_ != '\r') ++at_;
    }
    Token out;
    const char first = static_cast<char>(*at_);
    static constexpr struct { char is; Token::Kind kind; } SIGNS[] = {{'{', Token::OPEN}, {'}', Token::CLOSE}, {'[', Token::OPEN_BRACKET}, {']', Token::CLOSE_BRACKET},
                                                                      {',', Token::SEPARATOR}, {';', Token::SEPARATOR}};
    for (const auto &sign : SIGNS) if (first == sign.is) return ++at_, out.kind = sign.kind, out;
    if (first == '"' || first == '<') {
        const size_t end = left().find(first == '"' ? '"' : '>', 1);
        out.kind = Token::BROKEN;
        if (end == std::string_view::npos) return out;
        out.text = left().substr(1, end - 1);
        at_ += end + 1;
        if (first == '"') out.kind = Token::TEXT;
        else if (read_id(out.text, out.id)) out.kind = Token::ID;
        return out;
    }
    size_t size = 0;
    for (const std::string_view rest = left(); size < rest.size() && rest[size] && !std::isspace(static_cast<uint8_t>(rest[size])) && !std::strchr("{}[]<>,;\"", rest[size]); ++size) {
        if (rest.substr(size, 2) == "//") break;
    }
    if (!size) return out.kind = Token::BROKEN, out; // a > on its own
    out.text = left().substr(0, size);
    at_ += size;
    if (!read_number(out.text, out)) out.kind = Token::NAME;
    return out;
}

template <class T> bool Tokens::read(T &out)
{
    if (static_cast<size_t>(end_ - at_) < sizeof out) return at_ = end_, false;
    std::memcpy(&out, at_, sizeof out);
    at_ += sizeof out;
    return true;
}

Token Tokens::binary()
{
    enum : uint16_t { IS_NAME = 1, IS_STRING = 2, IS_INTEGER = 3, IS_GUID = 5, IS_INTEGERS = 6, IS_REALS = 7, IS_OPEN = 10, IS_CLOSE, IS_OPEN_PAREN, IS_CLOSE_PAREN, IS_OPEN_BRACKET, IS_CLOSE_BRACKET,
                      IS_OPEN_ANGLE, IS_CLOSE_ANGLE, IS_DOT, IS_COMMA, IS_SEMICOLON, IS_TEMPLATE = 31, IS_FIRST_WORD = 40, IS_LAST_WORD = 52 };
    static constexpr std::string_view WORDS[] = {"WORD", "DWORD", "FLOAT", "DOUBLE", "CHAR", "UCHAR", "SWORD", "SDWORD", "VOID", "STRING", "UNICODE", "CSTRING", "array"};
    Token out;
    if (listed_) {
        --listed_;
        out.kind = listed_reals_ ? Token::REAL : Token::INTEGER;
        uint32_t whole = 0;
        float narrow = 0;
        if (!listed_reals_) read(whole), out.integer = whole; // that they are there was seen when the list began
        else if (header_.wide_floats) read(out.real);
        else read(narrow), out.real = narrow;
        return out;
    }
    uint16_t code = 0;
    if (end_ - at_ < 2) return out; // there is a zero after the file
    read(code);
    // After a text comes what ends it, a semicolon or a comma. Microsoft's papers give that 32 bits, their files 16.
    if (after_text_ && !code) {
        if (end_ - at_ < 2) return out;
        read(code);
    }
    after_text_ = after_text_ && (code == IS_COMMA || code == IS_SEMICOLON);
    out.kind = Token::BROKEN;
    uint32_t count = 0;
    const auto left = [&] { return static_cast<size_t>(end_ - at_); };
    switch (code) {
    case IS_NAME: case IS_STRING:
        if (!read(count) || count > left()) return out;
        out.text = {reinterpret_cast<const char *>(at_), count};
        at_ += count;
        after_text_ = code == IS_STRING;
        return out.kind = code == IS_NAME ? Token::NAME : Token::TEXT, out;
    case IS_INTEGER:
        if (!read(count)) return out;
        return out.integer = count, out.kind = Token::INTEGER, out;
    case IS_GUID: return read(out.id) ? out.kind = Token::ID, out : out;
    case IS_INTEGERS: case IS_REALS:
        listed_reals_ = code == IS_REALS;
        if (!read(count) || count > left() / (listed_reals_ && header_.wide_floats ? 8 : 4)) return out;
        listed_ = count;
        return count ? binary() : (out.kind = Token::SEPARATOR, out); // an empty list is nothing
    case IS_OPEN: return out.kind = Token::OPEN, out;
    case IS_CLOSE: return out.kind = Token::CLOSE, out;
    case IS_OPEN_BRACKET: return out.kind = Token::OPEN_BRACKET, out;
    case IS_CLOSE_BRACKET: return out.kind = Token::CLOSE_BRACKET, out;
    case IS_COMMA: case IS_SEMICOLON: return out.kind = Token::SEPARATOR, out;
    case IS_DOT: return out.kind = Token::NAME, out.text = ".", out;
    case IS_TEMPLATE: return out.kind = Token::NAME, out.text = "template", out;
    default:
        if (code >= IS_FIRST_WORD && code <= IS_LAST_WORD) out.kind = Token::NAME, out.text = WORDS[code - IS_FIRST_WORD];
        return out;
    }
}

} // namespace xfile
