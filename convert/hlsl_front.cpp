// Lexer, preprocessor and parser for the small HLSL compiler.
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

std::vector<std::string> lex(const std::string &text)
{
    std::vector<std::string> tokens;
    for (size_t i = 0; i < text.size();) {
        unsigned char c = static_cast<unsigned char>(text[i]);
        if (!c || std::isspace(c)) { ++i; continue; }
        if (ident_start(static_cast<char>(c))) {
            size_t start = i++;
            while (i < text.size() && ident_char(text[i])) ++i;
            tokens.push_back(text.substr(start, i - start));
            continue;
        }
        if (std::isdigit(c) || (c == '.' && i + 1 < text.size() && std::isdigit(static_cast<unsigned char>(text[i + 1])))) {
            size_t start = i++;
            bool exponent = false;
            while (i < text.size()) {
                char d = text[i];
                if (std::isdigit(static_cast<unsigned char>(d)) || d == '.' || d == 'f' || d == 'F') { ++i; continue; }
                if ((d == 'e' || d == 'E') && !exponent) {
                    exponent = true;
                    ++i;
                    if (i < text.size() && (text[i] == '+' || text[i] == '-')) ++i;
                    continue;
                }
                break;
            }
            tokens.push_back(text.substr(start, i - start));
            continue;
        }
        if (i + 1 < text.size()) {
            std::string two = text.substr(i, 2);
            if (two == "##" || two == "++" || two == "--" || two == "+=" || two == "-=" || two == "*=" ||
                two == "/=" || two == "==" || two == "!=" || two == "<=" || two == ">=" || two == "&&" || two == "||") {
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
bool is_int_token(const std::string &t) { return is_number(t) && t.find_first_of(".eEfF") == std::string::npos; }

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
            if (i + 1 >= in.size() || in[i + 1] != "(") { out.push_back(t); continue; }
            size_t j = i + 2;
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
                args.back().push_back(in[j]);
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

struct Parser {
    const std::vector<std::string> &t;
    size_t p = 0;
    Program program;

    Parser(const std::vector<std::string> &tokens) : t(tokens) {}
    bool end() const { return p >= t.size(); }
    const std::string &peek(size_t ahead = 0) const
    {
        static const std::string none;
        return p + ahead < t.size() ? t[p + ahead] : none;
    }
    bool accept(const std::string &text)
    {
        if (peek() == text) { ++p; return true; }
        return false;
    }
    void expect(const std::string &text)
    {
        if (!accept(text)) throw std::runtime_error("shader: expected '" + text + "', found '" + peek() + "'");
    }
    std::string expect_ident()
    {
        if (end() || !is_ident(peek())) throw std::runtime_error("shader: expected a name, found '" + peek() + "'");
        return t[p++];
    }
    bool is_type_start(const std::string &tok) const
    {
        return tok == "float" || tok == "float2" || tok == "float3" || tok == "float4" || tok == "bool" ||
            tok == "int" || tok == "void" || tok == "sampler2D" || tok == "sampler" || program.structs.count(tok);
    }
    Type parse_type()
    {
        std::string name = expect_ident();
        if (name == "float") return scalar_type(1);
        if (name == "float2") return scalar_type(2);
        if (name == "float3") return scalar_type(3);
        if (name == "float4") return scalar_type(4);
        if (name == "bool") return bool_type();
        if (name == "int") return int_type();
        if (name == "void") { Type v; v.kind = Type::Void; v.comps = 0; return v; }
        if (name == "sampler2D" || name == "sampler") return sampler_type();
        if (program.structs.count(name)) return struct_type(name);
        throw std::runtime_error("shader: unknown type '" + name + "'");
    }
    std::pair<std::string, int> parse_semantic(const std::string &text)
    {
        size_t i = text.size();
        while (i > 0 && std::isdigit(static_cast<unsigned char>(text[i - 1]))) --i;
        int index = i < text.size() ? std::atoi(text.c_str() + i) : 0;
        return {text.substr(0, i), index};
    }
    int parse_register(char &kind)
    {
        expect("register");
        expect("(");
        std::string name = expect_ident();
        expect(")");
        if (name.empty()) throw std::runtime_error("shader: bad register");
        kind = name[0];
        return std::atoi(name.c_str() + 1);
    }
    void parse_struct()
    {
        expect("struct");
        StructDef def;
        def.name = expect_ident();
        expect("{");
        while (!accept("}")) {
            Field f;
            f.type = parse_type();
            f.name = expect_ident();
            expect(":");
            auto [sem, index] = parse_semantic(expect_ident());
            f.semantic = sem;
            f.semantic_index = index;
            expect(";");
            def.fields.push_back(f);
        }
        accept(";");
        program.structs[def.name] = def;
    }
    std::vector<Param> parse_params()
    {
        std::vector<Param> params;
        expect("(");
        if (accept(")")) return params;
        for (;;) {
            if (peek() == "in" || peek() == "out" || peek() == "inout") ++p;
            Param param;
            param.type = parse_type();
            param.name = expect_ident();
            params.push_back(param);
            if (accept(")")) break;
            expect(",");
        }
        return params;
    }
    void parse_function_rest(const Type &ret, const std::string &name)
    {
        Function f;
        f.ret = ret;
        f.name = name;
        f.params = parse_params();
        if (accept(":")) {
            auto [sem, index] = parse_semantic(expect_ident());
            f.semantic = sem;
            f.semantic_index = index;
        }
        f.body = parse_block();
        program.functions[name] = f;
    }
    std::shared_ptr<Expr> parse_init_list()
    {
        auto e = std::make_shared<Expr>();
        e->kind = Expr::InitList;
        expect("{");
        if (!accept("}")) {
            for (;;) {
                e->args.push_back(parse_ternary());
                if (accept("}")) break;
                expect(",");
            }
        }
        return e;
    }
    std::shared_ptr<Expr> parse_number()
    {
        std::string text = t[p++];
        auto e = std::make_shared<Expr>();
        e->kind = Expr::Literal;
        e->text = text;
        if (is_int_token(text)) {
            e->number = static_cast<float>(std::strtol(text.c_str(), nullptr, 0));
            e->is_int = true;
            e->int_value = static_cast<int>(std::strtol(text.c_str(), nullptr, 0));
        } else {
            e->number = std::strtof(text.c_str(), nullptr);
        }
        return e;
    }
    std::shared_ptr<Expr> parse_primary()
    {
        std::shared_ptr<Expr> e;
        if (end()) throw std::runtime_error("shader: unexpected end of expression");
        if (is_number(peek())) return parse_number();
        if (peek() == "(") {
            ++p;
            e = parse_ternary();
            expect(")");
            return e;
        }
        if (peek() == "{") return parse_init_list();
        if (is_ident(peek())) {
            std::string name = t[p++];
            if (name == "true" || name == "false") {
                e = std::make_shared<Expr>();
                e->kind = Expr::Literal;
                e->text = name;
                e->is_int = true;
                e->int_value = name == "true" ? 1 : 0;
                e->number = static_cast<float>(e->int_value);
                return e;
            }
            e = std::make_shared<Expr>();
            if (accept("(")) {
                e->kind = Expr::Call;
                e->text = name;
                if (!accept(")")) {
                    for (;;) {
                        e->args.push_back(parse_ternary());
                        if (accept(")")) break;
                        expect(",");
                    }
                }
            } else {
                e->kind = Expr::Ident;
                e->text = name;
            }
            return e;
        }
        throw std::runtime_error("shader: unexpected token '" + peek() + "'");
    }
    std::shared_ptr<Expr> parse_postfix()
    {
        auto e = parse_primary();
        for (;;) {
            if (accept(".")) {
                auto field = std::make_shared<Expr>();
                field->kind = Expr::Field;
                field->args.push_back(e);
                field->text = expect_ident();
                e = field;
            } else if (accept("++") || accept("--")) {
                auto unary = std::make_shared<Expr>();
                unary->kind = Expr::Unary;
                unary->text = "++";
                unary->args.push_back(e);
                e = unary;
            } else break;
        }
        return e;
    }
    std::shared_ptr<Expr> parse_unary()
    {
        if (peek() == "-" || peek() == "!" || peek() == "+") {
            auto e = std::make_shared<Expr>();
            e->kind = Expr::Unary;
            e->text = t[p++];
            e->args.push_back(parse_unary());
            return e;
        }
        return parse_postfix();
    }
    std::shared_ptr<Expr> binary(const std::string &op, std::shared_ptr<Expr> a, std::shared_ptr<Expr> b)
    {
        auto e = std::make_shared<Expr>();
        e->kind = Expr::Binary;
        e->text = op;
        e->args.push_back(std::move(a));
        e->args.push_back(std::move(b));
        return e;
    }
    template <class Next> std::shared_ptr<Expr> level(Next next, const std::vector<std::string> &ops)
    {
        auto left = (this->*next)();
        for (;;) {
            bool matched = false;
            for (const std::string &op : ops) {
                if (accept(op)) { left = binary(op, left, (this->*next)()); matched = true; break; }
            }
            if (!matched) break;
        }
        return left;
    }
    std::shared_ptr<Expr> parse_mul() { return level(&Parser::parse_unary, {"*", "/"}); }
    std::shared_ptr<Expr> parse_add() { return level(&Parser::parse_mul, {"+", "-"}); }
    std::shared_ptr<Expr> parse_rel() { return level(&Parser::parse_add, {"<=", ">=", "<", ">"}); }
    std::shared_ptr<Expr> parse_eq() { return level(&Parser::parse_rel, {"==", "!="}); }
    std::shared_ptr<Expr> parse_and() { return level(&Parser::parse_eq, {"&&"}); }
    std::shared_ptr<Expr> parse_or() { return level(&Parser::parse_and, {"||"}); }
    std::shared_ptr<Expr> parse_ternary()
    {
        auto cond = parse_or();
        if (accept("?")) {
            auto e = std::make_shared<Expr>();
            e->kind = Expr::Ternary;
            e->args.push_back(cond);
            e->args.push_back(parse_ternary());
            expect(":");
            e->args.push_back(parse_ternary());
            return e;
        }
        return cond;
    }
    bool statement_is_declaration() const
    {
        if (peek() == "const") return true;
        if (!is_type_start(peek())) return false;
        if (program.structs.count(peek()) && p + 1 < t.size() && !is_ident(peek(1))) return false;
        if (peek() == "float" || peek() == "float2" || peek() == "float3" || peek() == "float4" ||
            peek() == "bool" || peek() == "int" || peek() == "sampler2D" || peek() == "sampler") return true;
        return p + 1 < t.size() && is_ident(t[p + 1]) &&
            t[p + 1] != "=" && program.structs.count(peek());
    }
    std::shared_ptr<Stmt> parse_block()
    {
        auto s = std::make_shared<Stmt>();
        s->kind = Stmt::Block;
        expect("{");
        while (!accept("}")) {
            if (end()) throw std::runtime_error("shader: unclosed block");
            s->list.push_back(parse_statement());
        }
        return s;
    }
    std::shared_ptr<Stmt> parse_declaration()
    {
        bool is_const = accept("const");
        (void)is_const;
        Type type = parse_type();
        auto block = std::make_shared<Stmt>();
        block->kind = Stmt::Block;
        for (;;) {
            auto s = std::make_shared<Stmt>();
            s->kind = Stmt::Var;
            s->type = type;
            s->name = expect_ident();
            if (accept("=")) s->expr = peek() == "{" ? parse_init_list() : parse_ternary();
            block->list.push_back(s);
            if (!accept(",")) break;
        }
        expect(";");
        return block->list.size() == 1 ? block->list[0] : block;
    }
    std::shared_ptr<Stmt> parse_for()
    {
        expect("for");
        expect("(");
        if (is_type_start(peek())) parse_type();
        auto s = std::make_shared<Stmt>();
        s->kind = Stmt::For;
        s->for_var = expect_ident();
        if (!accept("=")) throw std::runtime_error("shader: for loop must start at a constant");
        s->init = parse_ternary();
        expect(";");
        s->cond = parse_ternary();
        expect(";");
        std::string step = expect_ident();
        if (step != s->for_var) throw std::runtime_error("shader: unsupported for loop step");
        if (accept("++")) s->for_post = true;
        else if (accept("++")) s->for_post = true;
        else throw std::runtime_error("shader: for loop must count by one");
        expect(")");
        s->then_part = parse_statement();
        return s;
    }
    std::shared_ptr<Stmt> parse_statement()
    {
        if (accept(";")) { auto s = std::make_shared<Stmt>(); s->kind = Stmt::Block; return s; }
        if (peek() == "{") return parse_block();
        if (accept("return")) {
            auto s = std::make_shared<Stmt>();
            s->kind = Stmt::Return;
            if (!accept(";")) { s->expr = parse_ternary(); expect(";"); }
            return s;
        }
        if (accept("if")) {
            auto s = std::make_shared<Stmt>();
            s->kind = Stmt::If;
            expect("(");
            s->cond = parse_ternary();
            expect(")");
            s->then_part = parse_statement();
            if (accept("else")) s->else_part = parse_statement();
            return s;
        }
        if (peek() == "for") return parse_for();
        if (accept("break")) { expect(";"); auto s = std::make_shared<Stmt>(); s->kind = Stmt::Break; return s; }
        if (statement_is_declaration()) return parse_declaration();
        auto expr = parse_ternary();
        if (peek() == "=" || peek() == "+=" || peek() == "-=" || peek() == "*=" || peek() == "/=") {
            auto s = std::make_shared<Stmt>();
            s->kind = Stmt::Assign;
            s->op = t[p++];
            s->expr = expr;
            s->init = parse_ternary(); // lhs in expr, rhs in init
            expect(";");
            return s;
        }
        expect(";");
        auto s = std::make_shared<Stmt>();
        s->kind = Stmt::ExprStmt;
        s->expr = expr;
        return s;
    }
    Program run()
    {
        while (!end()) {
            if (peek() == "struct") { parse_struct(); continue; }
            Type type = parse_type();
            std::string name = expect_ident();
            if (peek() == "(") { parse_function_rest(type, name); continue; }
            Global g;
            g.type = type;
            g.name = name;
            expect(":");
            char kind = 0;
            g.reg_index = parse_register(kind);
            g.reg_type = kind;
            expect(";");
            program.globals.push_back(g);
        }
        return program;
    }
};

}

std::vector<std::string> preprocess(const std::string &source)
{
    std::string clean = strip_comments(source);
    Preprocessor pp;
    std::string active_text;
    std::vector<std::string> lines;
    size_t start = 0;
    while (start <= clean.size()) {
        size_t end = clean.find('\n', start);
        if (end == std::string::npos) end = clean.size();
        lines.push_back(clean.substr(start, end - start));
        if (end == clean.size()) break;
        start = end + 1;
    }
    struct Cond { bool parent, active, taken; };
    std::vector<Cond> stack;
    bool active = true;
    for (const std::string &raw : lines) {
        std::string line = trim(raw);
        if (!line.empty() && line[0] == '#') {
            std::string rest = trim(line.substr(1));
            size_t space = 0;
            while (space < rest.size() && !std::isspace(static_cast<unsigned char>(rest[space]))) ++space;
            std::string directive = rest.substr(0, space);
            std::string tail = trim(rest.substr(space));
            if (directive == "ifdef" || directive == "ifndef") {
                auto found = pp.macros.count(tail) != 0;
                bool cond = directive == "ifdef" ? found : !found;
                stack.push_back({active, active && cond, cond});
                active = active && cond;
            } else if (directive == "else") {
                if (stack.empty()) throw std::runtime_error("shader: #else without #ifdef");
                auto &c = stack.back();
                c.active = c.parent && !c.taken;
                c.taken = true;
                active = c.active;
            } else if (directive == "endif") {
                if (stack.empty()) throw std::runtime_error("shader: #endif without #ifdef");
                active = stack.back().parent;
                stack.pop_back();
            } else if (directive == "define" && active) {
                size_t i = 0;
                while (i < tail.size() && ident_char(tail[i])) ++i;
                std::string name = tail.substr(0, i);
                Macro m;
                if (i < tail.size() && tail[i] == '(') {
                    m.function = true;
                    ++i;
                    for (;;) {
                        while (i < tail.size() && std::isspace(static_cast<unsigned char>(tail[i]))) ++i;
                        if (i < tail.size() && tail[i] == ')') break;
                        size_t begin = i;
                        while (i < tail.size() && ident_char(tail[i])) ++i;
                        if (i == begin) throw std::runtime_error("shader: bad macro parameter");
                        m.params.push_back(tail.substr(begin, i - begin));
                        while (i < tail.size() && std::isspace(static_cast<unsigned char>(tail[i]))) ++i;
                        if (i < tail.size() && tail[i] == ',') ++i;
                    }
                    if (i >= tail.size()) throw std::runtime_error("shader: unclosed macro parameters");
                    ++i;
                }
                m.body = lex(trim(tail.substr(i)));
                pp.macros[name] = m;
            }
            active_text += '\n';
            continue;
        }
        if (active) active_text += raw + '\n';
    }
    std::vector<std::string> tokens = lex(active_text);
    return pp.expand(tokens);
}

Program parse_program(const std::vector<std::string> &tokens)
{
    Parser parser(tokens);
    return parser.run();
}

}
