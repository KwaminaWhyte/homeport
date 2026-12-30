// The preprocessor of the small HLSL compiler: a text without comments, with its conditions and macros worked out, as words.
#ifndef CONVERT_HLSL_TEXT_H
#define CONVERT_HLSL_TEXT_H

#include "hlsl_internal.h"

#include <cctype>
#include <cstdlib>
#include <cstring>
#include <stdexcept>

namespace hlsl {
namespace {

bool ident_start(char c) { return std::isalpha(static_cast<unsigned char>(c)) || c == '_'; }
bool ident_char(char c) { return std::isalnum(static_cast<unsigned char>(c)) || c == '_'; }

std::string strip_comments(const std::string &source)
{
    std::string out;
    out.reserve(source.size());
    for (size_t i = 0; i < source.size();) {
        if (source[i] == '/' && i + 1 < source.size() && source[i + 1] == '/') {
            while (i < source.size() && source[i] != '\n') ++i;
        } else if (source[i] == '/' && i + 1 < source.size() && source[i + 1] == '*') {
            i += 2;
            while (i + 1 < source.size() && !(source[i] == '*' && source[i + 1] == '/')) {
                if (source[i] == '\n') out += '\n';
                ++i;
            }
            i = i + 2 <= source.size() ? i + 2 : source.size();
        } else {
            out += source[i++];
        }
    }
    return out;
}

// The number of a line among the words, for errors: only the parser of models 4 and 5 asks for them.
constexpr char LINE_MARK = '\1';
bool is_line_mark(const std::string &t) { return !t.empty() && t[0] == LINE_MARK; }

std::vector<std::string> lex(const std::string &text)
{
    std::vector<std::string> tokens;
    for (size_t i = 0; i < text.size();) {
        unsigned char c = static_cast<unsigned char>(text[i]);
        if (c == LINE_MARK) {
            const size_t end = std::min(text.find(' ', i), text.size());
            tokens.push_back(text.substr(i, end - i));
            i = end;
            continue;
        }
        if (!c || std::isspace(c)) { ++i; continue; }
        if (c == '"') { // in effects alone
            const size_t end = text.find('"', i + 1);
            if (end == std::string::npos) throw std::runtime_error("shader: unclosed string");
            tokens.push_back(text.substr(i, end + 1 - i));
            i = end + 1;
            continue;
        }
        if (ident_start(static_cast<char>(c))) {
            size_t start = i++;
            while (i < text.size() && ident_char(text[i])) ++i;
            tokens.push_back(text.substr(start, i - start));
            continue;
        }
        if (std::isdigit(c) || (c == '.' && i + 1 < text.size() && std::isdigit(static_cast<unsigned char>(text[i + 1])))) {
            size_t start = i++;
            const auto digits = [&] { while (i < text.size() && std::isdigit(static_cast<unsigned char>(text[i]))) ++i; };
            if (c == '0' && i < text.size() && (text[i] == 'x' || text[i] == 'X')) {
                for (++i; i < text.size() && std::isxdigit(static_cast<unsigned char>(text[i]));) ++i;
            } else {
                digits();
                if (c != '.' && i < text.size() && text[i] == '.') ++i, digits();
                if (i < text.size() && (text[i] == 'e' || text[i] == 'E')) {
                    ++i;
                    if (i < text.size() && (text[i] == '+' || text[i] == '-')) ++i;
                    digits();
                }
                if (i < text.size() && std::strchr("fFhH", text[i])) ++i;
            }
            if (i < text.size() && std::strchr("uUlL", text[i])) ++i; // whole numbers: 1u, 0xffL
            tokens.push_back(text.substr(start, i - start));
            continue;
        }
        if (i + 1 < text.size()) {
            std::string two = text.substr(i, 2);
            if (two == "##" || two == "++" || two == "--" || two == "+=" || two == "-=" || two == "*=" ||
                two == "/=" || two == "%=" || two == "::" || two == "==" || two == "!=" || two == "<=" || two == ">=" || two == "&&" || two == "||") {
                tokens.push_back(two);
                i += 2;
                continue;
            }
        }
        tokens.push_back(std::string(1, static_cast<char>(c)));
        ++i;
    }
    return tokens;
}

bool is_number(const std::string &t)
{
    return !t.empty() && (std::isdigit(static_cast<unsigned char>(t[0])) ||
        (t[0] == '.' && t.size() > 1 && std::isdigit(static_cast<unsigned char>(t[1]))));
}
bool is_ident(const std::string &t) { return !t.empty() && ident_start(t[0]); }
bool is_hex(const std::string &t) { return t.size() > 2 && t[0] == '0' && (t[1] == 'x' || t[1] == 'X'); }
bool is_int_token(const std::string &t) { return is_number(t) && (is_hex(t) || t.find_first_of(".eEfFhH") == std::string::npos); }

struct Macro {
    bool function = false;
    std::vector<std::string> params;
    std::vector<std::string> body;
};

struct Preprocessor {
    std::map<std::string, Macro> macros;
    int depth = 0;

    std::vector<std::string> expand(const std::vector<std::string> &in)
    {
        if (++depth > 64) throw std::runtime_error("macro expansion is too deep");
        std::vector<std::string> out;
        for (size_t i = 0; i < in.size(); ++i) {
            const std::string &t = in[i];
            auto found = macros.find(t);
            if (found == macros.end() || !is_ident(t)) { out.push_back(t); continue; }
            const Macro &m = found->second;
            if (!m.function) {
                std::vector<std::string> body = expand(m.body);
                out.insert(out.end(), body.begin(), body.end());
                continue;
            }
            size_t j = i + 1;
            while (j < in.size() && is_line_mark(in[j])) ++j;
            if (j >= in.size() || in[j++] != "(") { out.push_back(t); continue; }
            std::vector<std::vector<std::string>> args(1);
            int parens = 0;
            for (; j < in.size(); ++j) {
                if (in[j] == "(") ++parens;
                else if (in[j] == ")") {
                    if (!parens) break;
                    --parens;
                } else if (in[j] == "," && !parens) {
                    args.emplace_back();
                    continue;
                }
                if (!is_line_mark(in[j])) args.back().push_back(in[j]);
            }
            if (j >= in.size()) throw std::runtime_error("unclosed macro call");
            if (args.size() == 1 && args[0].empty() && m.params.empty()) args.clear();
            if (args.size() != m.params.size()) throw std::runtime_error("wrong number of macro arguments");
            std::map<std::string, std::vector<std::string>> values;
            for (size_t k = 0; k < args.size(); ++k) values[m.params[k]] = expand(args[k]);
            std::vector<std::string> sub;
            for (size_t k = 0; k < m.body.size(); ++k) {
                if (m.body[k] == "##") {
                    if (sub.empty() || k + 1 >= m.body.size()) throw std::runtime_error("bad token paste");
                    std::string left = sub.back();
                    sub.pop_back();
                    const std::string &next = m.body[++k];
                    std::string right;
                    auto it = values.find(next);
                    if (it != values.end()) {
                        if (it->second.empty()) throw std::runtime_error("empty token paste");
                        right = it->second.front();
                    } else right = next;
                    sub.push_back(left + right);
                    continue;
                }
                auto it = values.find(m.body[k]);
                if (it != values.end()) sub.insert(sub.end(), it->second.begin(), it->second.end());
                else sub.push_back(m.body[k]);
            }
            std::vector<std::string> expanded = expand(sub);
            out.insert(out.end(), expanded.begin(), expanded.end());
            i = j;
        }
        --depth;
        return out;
    }
};

std::string trim(const std::string &s)
{
    size_t a = 0, b = s.size();
    while (a < b && std::isspace(static_cast<unsigned char>(s[a]))) ++a;
    while (b > a && std::isspace(static_cast<unsigned char>(s[b - 1]))) --b;
    return s.substr(a, b - a);
}

// What stands behind #if and #elif: whole numbers, defined, and the operators of C. A name that is no macro is 0.
struct Condition {
    const std::vector<std::string> &t;
    size_t p = 0;
    int depth = 0;

    const std::string &peek() const { static const std::string none; return p < t.size() ? t[p] : none; }
    bool accept(const char *text) { return peek() == text && ++p; }
    [[noreturn]] static void bad() { throw std::runtime_error("shader: a condition of #if that cannot be worked out"); }
    long value()
    {
        if (depth > 100) bad();
        if (accept("!")) return ++depth, !value();
        if (accept("-")) return ++depth, -value();
        if (accept("+")) return ++depth, value();
        if (accept("(")) {
            ++depth;
            const long v = either();
            if (!accept(")")) bad();
            return v;
        }
        const std::string word = peek();
        ++p;
        if (is_int_token(word)) return std::strtol(word.c_str(), nullptr, 0);
        if (is_ident(word)) return 0;
        bad();
    }
    long of(int level) // * and / bind closest, && loosest
    {
        static const std::vector<std::vector<std::string>> operators = {{"&&"}, {"==", "!="}, {"<=", ">=", "<", ">"}, {"+", "-"}, {"*", "/", "%"}};
        if (level == (int)operators.size()) return value();
        long a = of(level + 1);
        for (bool again = true; again;) {
            again = false;
            for (const std::string &op : operators[(size_t)level]) {
                if (!accept(op.c_str())) continue;
                const long b = of(level + 1);
                if ((op == "/" || op == "%") && !b) bad();
                a = op == "&&" ? a && b : op == "==" ? a == b : op == "!=" ? a != b : op == "<=" ? a <= b : op == ">=" ? a >= b : op == "<" ? a < b : op == ">" ? a > b
                    : op == "+" ? a + b : op == "-" ? a - b : op == "*" ? a * b : op == "/" ? a / b : a % b;
                again = true;
                break;
            }
        }
        return a;
    }
    long either()
    {
        long a = of(0);
        while (accept("||")) { const long b = of(0); a = a || b; }
        return a;
    }
    bool holds()
    {
        const bool yes = either() != 0;
        if (p < t.size()) bad();
        return yes;
    }
};

bool condition_holds(Preprocessor &pp, const std::string &text)
{
    std::vector<std::string> asked = lex(text), words;
    for (size_t i = 0; i < asked.size(); ++i) { // defined X, defined(X): before the macros are put in
        if (asked[i] != "defined") { words.push_back(asked[i]); continue; }
        const bool brackets = i + 1 < asked.size() && asked[i + 1] == "(";
        i += brackets ? 2 : 1;
        if (i >= asked.size() || (brackets && (i + 1 >= asked.size() || asked[i + 1] != ")"))) Condition::bad();
        words.push_back(pp.macros.count(asked[i]) ? "1" : "0");
        i += brackets;
    }
    words = pp.expand(words);
    return Condition{words}.holds();
}

std::string without_joined_lines(const std::string &source) // a line that ends with a backslash goes on in the next
{
    std::string out;
    out.reserve(source.size());
    size_t joined = 0; // empty lines take their place, so that the ones behind them keep their numbers
    for (size_t i = 0; i < source.size(); ++i) {
        if (source[i] == '\\' && i + 1 < source.size() && source[i + 1] == '\n') ++i, ++joined;
        else if (source[i] == '\\' && i + 2 < source.size() && source[i + 1] == '\r' && source[i + 2] == '\n') i += 2, ++joined;
        else if (out += source[i]; source[i] == '\n') out.append(joined, '\n'), joined = 0;
    }
    return out;
}

void define(Preprocessor &pp, const std::string &tail)
{
    size_t i = 0;
    while (i < tail.size() && ident_char(tail[i])) ++i;
    const std::string name = tail.substr(0, i);
    Macro m;
    if (i < tail.size() && tail[i] == '(') {
        m.function = true;
        ++i;
        for (;;) {
            while (i < tail.size() && std::isspace(static_cast<unsigned char>(tail[i]))) ++i;
            if (i < tail.size() && tail[i] == ')') break;
            const size_t begin = i;
            while (i < tail.size() && ident_char(tail[i])) ++i;
            if (i == begin) throw std::runtime_error("shader: bad macro parameter");
            m.params.push_back(tail.substr(begin, i - begin));
            while (i < tail.size() && std::isspace(static_cast<unsigned char>(tail[i]))) ++i;
            if (i < tail.size() && tail[i] == ',') ++i;
        }
        ++i;
    }
    m.body = lex(trim(tail.substr(i)));
    pp.macros[name] = m;
}

}
}

#endif
