// The parser of the small HLSL compiler, and where the constants of a shader lie.
#include "hlsl_text.h"

#include <algorithm>
#include <cctype>
#include <cstdlib>
#include <cstring>
#include <set>
#include <stdexcept>

namespace hlsl {
namespace {

// float, float3, int2, bool, half4x4 and the like; vector is float4 and matrix is float4x4. There is one size of number.
bool number_type(const std::string &t, Type &type)
{
    type = scalar_type(4);
    if (t == "vector") return true;
    if (t == "matrix") return type.rows = 4, true;
    static const struct { const char *name; Type::Kind kind; } kinds[] = {{"float", Type::Float}, {"half", Type::Float}, {"double", Type::Float}, {"fixed", Type::Float},
        {"int", Type::Int}, {"uint", Type::Int}, {"bool", Type::Bool}};
    for (const auto &k : kinds) {
        const size_t n = std::strlen(k.name);
        if (t.compare(0, n, k.name)) continue;
        const std::string size = t.substr(n);
        const auto one = [&](size_t i) { return size[i] >= '1' && size[i] <= '4'; };
        type.kind = k.kind;
        if (size.empty()) return type.comps = 1, true;
        if (size.size() == 1 && one(0)) return type.comps = size[0] - '0', true;
        if (size.size() == 3 && size[1] == 'x' && one(0) && one(2)) return type.rows = size[0] - '0', type.comps = size[2] - '0', true;
    }
    return false;
}

bool is_technique(const std::string &t)
{
    static const std::set<std::string> names = {"technique", "Technique", "TECHNIQUE"};
    return names.count(t) != 0;
}
// Texts and shaders are values of an effect alone: here they are like textures that no shader reads.
bool object_type(const std::string &t, Type &type)
{
    static const std::set<std::string> samplers = {"sampler", "sampler1D", "sampler2D", "sampler3D", "samplerCUBE", "SamplerState"},
        textures = {"texture", "texture1D", "texture2D", "texture3D", "textureCUBE", "Texture", "Texture1D", "Texture2D", "Texture3D", "TextureCube",
            "string", "String", "vertexshader", "vertexShader", "VertexShader", "pixelshader", "pixelShader", "PixelShader"};
    type = scalar_type(1);
    type.kind = samplers.count(t) ? Type::Sampler : Type::Texture;
    return type.kind == Type::Sampler || textures.count(t);
}

struct Parser {
    const std::vector<std::string> &t;
    size_t p = 0;
    int depth = 0;
    Program program;

    struct Deeper { // a text of nothing but brackets must not take the whole stack
        int &depth;
        explicit Deeper(int &d) : depth(d) { if (++depth > 200) throw std::runtime_error("shader: nested too deeply"); }
        ~Deeper() { --depth; }
        Deeper(const Deeper &) = delete;
        Deeper &operator=(const Deeper &) = delete;
    };

    Parser(const std::vector<std::string> &tokens) : t(tokens) {}
    virtual ~Parser() = default;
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
    virtual bool is_type_start(const std::string &tok) const
    {
        Type any;
        return tok == "void" || program.structs.count(tok) || number_type(tok, any) || object_type(tok, any);
    }
    virtual Type parse_type()
    {
        while (accept("const") || accept("precise")) {}
        if (peek() == "row_major") throw std::runtime_error("shader: row_major is not supported yet");
        accept("column_major");
        if (peek() == "struct") return parse_struct();
        if (peek() == "unsigned") ++p;
        const std::string name = expect_ident();
        Type type;
        if (program.structs.count(name)) return struct_type(name);
        if (number_type(name, type) || object_type(name, type)) return type;
        if (name == "void") { type.kind = Type::Void; type.comps = 0; return type; }
        throw std::runtime_error("shader: unknown type '" + name + "'");
    }
    // [4] behind a name. [] takes its size from the first value.
    void parse_array(Type &type, bool open = false)
    {
        if (!accept("[")) return;
        if (open && accept("]")) { type.elements = -1; return; }
        const long n = whole_number(*parse_ternary());
        expect("]");
        if (n < 1 || n > 4096) throw std::runtime_error("shader: an array of " + std::to_string(n));
        if (peek() == "[") throw std::runtime_error("shader: an array of arrays is not supported yet");
        type.elements = (int)n;
    }
    static long whole_number(const Expr &e)
    {
        if (e.kind == Expr::Literal && e.is_int) return (long)e.number;
        if (e.kind == Expr::Binary && e.args.size() == 2) {
            const long a = whole_number(*e.args[0]), b = whole_number(*e.args[1]);
            if (e.text == "+") return a + b;
            if (e.text == "-") return a - b;
            if (e.text == "*" && a < 65536 && b < 65536) return a * b;
            if (e.text == "/" && b) return a / b;
        }
        throw std::runtime_error("shader: the size of an array must be a whole number");
    }
    template <class Named> void parse_meaning(Named &named) // : TEXCOORD0
    {
        if (!accept(":")) return;
        auto [semantic, index] = parse_semantic(expect_ident());
        for (char &c : semantic) if (!keeps_letters()) c = (char)std::toupper((unsigned char)c);
        named.semantic = semantic, named.semantic_index = index;
    }
    virtual bool keeps_letters() const { return false; } // of a semantic, which reflection shows to a program of Direct3D 10
    void skip(const std::string &open, const std::string &close) // from the bracket to its partner
    {
        int within = 0;
        do {
            if (end()) throw std::runtime_error("shader: the text ends before " + open + " is closed");
            within += peek() == open, within -= peek() == close;
            ++p;
        } while (within);
    }
    std::pair<std::string, int> parse_semantic(const std::string &text)
    {
        size_t i = text.size();
        while (i > 0 && std::isdigit(static_cast<unsigned char>(text[i - 1]))) --i;
        int index = i < text.size() ? std::atoi(text.c_str() + i) : 0;
        return {text.substr(0, i), index};
    }
    virtual int parse_register(char &kind, uint32_t &)
    {
        expect("register");
        expect("(");
        std::string name = expect_ident();
        if (name[1] == 's' && accept(",")) name = expect_ident(); // register(ps, s0)
        expect(")");
        kind = name[0];
        return std::atoi(name.c_str() + 1);
    }
    // One word on how a value comes from the corners of a triangle to a pixel, and the like.
    virtual bool says_how(std::string &how)
    {
        for (const char *word : {"centroid", "nointerpolation", "linear", "noperspective"}) if (accept(word)) return how += std::string(word) + " ", true;
        return false;
    }
    virtual bool parse_method(const std::string &, const Type &) { return false; } // of a struct, which only models 4 and 5 have
    virtual Type parse_struct() // struct A { ... }, struct { ... }, or struct A where A is known already
    {
        expect("struct");
        StructDef def;
        def.name = peek() == "{" ? "struct " + std::to_string(program.structs.size()) : expect_ident();
        if (peek() != "{" && program.structs.count(def.name)) return struct_type(def.name);
        expect("{");
        while (!accept("}")) {
            std::string how;
            while (says_how(how)) {}
            const Type type = parse_type();
            if (parse_method(def.name, type)) continue;
            do {
                Field f;
                f.type = type, f.how = how;
                f.name = expect_ident();
                parse_array(f.type);
                parse_meaning(f);
                def.fields.push_back(f);
            } while (accept(","));
            expect(";");
        }
        program.structs[def.name] = def;
        return struct_type(def.name);
    }
    std::vector<Param> parse_params()
    {
        std::vector<Param> params;
        expect("(");
        if (accept(")")) return params;
        if (peek() == "void" && peek(1) == ")") return p += 2, params;
        for (;;) {
            Param param;
            for (bool more = true; more;) {
                if (accept("out")) param.in = false, param.out = true;
                else if (accept("inout")) param.out = true;
                else if (accept("uniform")) param.uniform = true;
                else more = accept("in") || accept("const") || says_how(param.how);
            }
            param.type = parse_type();
            param.name = expect_ident();
            parse_array(param.type);
            while (peek() == ":") {
                if (peek(1) != "register") { parse_meaning(param); continue; }
                ++p;
                char kind = 0;
                uint32_t space = 0;
                param.reg_index = parse_register(kind, space), param.reg_type = kind;
            }
            if (accept("=")) param.init = parse_ternary();
            params.push_back(param);
            if (accept(")")) break;
            expect(",");
        }
        return params;
    }
    virtual void parse_function_rest(const Type &ret, const std::string &name)
    {
        Function f;
        f.ret = ret;
        f.name = name;
        f.params = parse_params();
        parse_meaning(f);
        if (accept(";")) return; // said before it is written
        f.body = parse_block();
        for (const Function &other : program.functions[name]) {
            bool same = other.params.size() == f.params.size();
            for (size_t i = 0; same && i < f.params.size(); ++i) same = other.params[i].type == f.params[i].type;
            if (same) throw std::runtime_error("shader: the function " + name + " is written twice");
        }
        program.functions[name].push_back(f);
    }
    std::shared_ptr<Expr> parse_init_list()
    {
        const Deeper deeper(depth);
        auto e = std::make_shared<Expr>();
        e->kind = Expr::InitList;
        expect("{");
        if (!accept("}")) {
            for (;;) {
                e->args.push_back(peek() == "{" ? parse_init_list() : parse_ternary());
                if (accept("}")) break;
                expect(",");
                if (accept("}")) break;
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
        e->is_int = is_int_token(text);
        e->number = e->is_int ? static_cast<float>(std::strtoll(text.c_str(), nullptr, 0)) : std::strtof(text.c_str(), nullptr);
        return e;
    }
    std::shared_ptr<Expr> parse_primary()
    {
        std::shared_ptr<Expr> e;
        if (end()) throw std::runtime_error("shader: unexpected end of expression");
        if (is_number(peek())) return parse_number();
        if (peek() == "(") {
            ++p;
            if (is_type_start(peek()) && (peek(1) == ")" || peek(1) == "[")) { // (float3)x
                e = std::make_shared<Expr>();
                e->kind = Expr::Cast;
                e->type = parse_type();
                parse_array(e->type);
                expect(")");
                e->args.push_back(parse_unary());
                return e;
            }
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
                e->number = name == "true";
                return e;
            }
            e = std::make_shared<Expr>();
            if (accept("(")) {
                e->kind = Expr::Call;
                if (is_type_start(name)) --p, --p, e->type = parse_type(), ++p; // float3(1, 2, 3)
                else e->text = name;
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
    virtual std::shared_ptr<Expr> parse_postfix()
    {
        auto e = parse_primary();
        for (;;) {
            if (accept(".")) {
                auto field = std::make_shared<Expr>();
                field->kind = Expr::Field;
                field->args.push_back(e);
                field->text = expect_ident();
                e = field;
            } else if (accept("[")) {
                auto index = std::make_shared<Expr>();
                index->kind = Expr::Index;
                index->args = {e, parse_ternary()};
                expect("]");
                e = index;
            } else break;
        }
        return e;
    }
    virtual std::shared_ptr<Expr> parse_unary()
    {
        const Deeper deeper(depth);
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
    std::shared_ptr<Expr> parse_mul() { return level(&Parser::parse_unary, {"*", "/", "%"}); }
    std::shared_ptr<Expr> parse_add() { return level(&Parser::parse_mul, {"+", "-"}); }
    std::shared_ptr<Expr> parse_rel() { return level(&Parser::parse_add, {"<=", ">=", "<", ">"}); }
    std::shared_ptr<Expr> parse_eq() { return level(&Parser::parse_rel, {"==", "!="}); }
    std::shared_ptr<Expr> parse_and() { return level(&Parser::parse_eq, {"&&"}); }
    virtual std::shared_ptr<Expr> parse_or() { return level(&Parser::parse_and, {"||"}); }
    virtual std::shared_ptr<Expr> parse_ternary()
    {
        const Deeper deeper(depth);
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
        return peek() == "const" || peek() == "static" || peek() == "struct" || peek() == "row_major" || (is_type_start(peek()) && (is_ident(peek(1)) || peek(1) == "<"));
    }
    std::shared_ptr<Stmt> parse_block()
    {
        auto s = std::make_shared<Stmt>();
        s->kind = Stmt::Block;
        expect("{");
        while (!accept("}")) {
            if (end()) throw std::runtime_error("shader: the text ends in a block");
            s->list.push_back(parse_statement());
        }
        return s;
    }
    std::shared_ptr<Stmt> parse_declaration()
    {
        while (accept("const") || accept("static")) {}
        Type type = parse_type();
        auto block = std::make_shared<Stmt>();
        block->kind = Stmt::Block;
        for (;;) {
            auto s = std::make_shared<Stmt>();
            s->kind = Stmt::Var;
            s->type = type;
            s->name = expect_ident();
            parse_array(s->type, true);
            if (accept("=")) s->expr = peek() == "{" ? parse_init_list() : parse_ternary();
            block->list.push_back(s);
            if (!accept(",")) break;
        }
        expect(";");
        if (block->list.size() == 1) return block->list[0];
        block->name = "names"; // they are the names of the block around it
        return block;
    }
    static std::shared_ptr<Stmt> made(Stmt::Kind kind)
    {
        auto s = std::make_shared<Stmt>();
        s->kind = kind;
        return s;
    }
    bool assigns() const
    {
        const std::string &op = peek();
        return op == "=" || op == "+=" || op == "-=" || op == "*=" || op == "/=" || op == "%=";
    }
    // One or more of them, with commas; without the semicolon
    virtual std::shared_ptr<Stmt> parse_simple()
    {
        auto first = parse_one();
        if (peek() != ",") return first;
        auto all = made(Stmt::Block);
        all->name = "names"; // no block of its own
        all->list.push_back(first);
        while (accept(",")) all->list.push_back(parse_one());
        return all;
    }
    // x = 1, x += 2, x = y = 3, x++ and ++x, or only a call
    std::shared_ptr<Stmt> parse_one()
    {
        std::string step = peek() == "++" || peek() == "--" ? t[p++] : "";
        auto expr = parse_ternary();
        auto s = made(Stmt::Assign);
        s->expr = expr;
        if (step.empty() && (peek() == "++" || peek() == "--")) step = t[p++];
        if (!step.empty()) {
            s->op = step == "++" ? "+=" : "-=";
            s->init = std::make_shared<Expr>();
            s->init->text = "1", s->init->number = 1, s->init->is_int = true;
            return s;
        }
        if (assigns()) {
            s->op = t[p++];
            const size_t behind = p;
            s->init = peek() == "{" ? parse_init_list() : parse_ternary(); // lhs in expr, rhs in init
            if (!assigns()) return s;
            const Deeper deeper(depth);
            p = behind;
            auto both = made(Stmt::Block);
            both->name = "names";
            both->list = {parse_one(), s}; // y = 3; x = y
            return both;
        }
        s->kind = Stmt::ExprStmt;
        return s;
    }
    std::shared_ptr<Stmt> parse_for()
    {
        expect("for");
        expect("(");
        auto s = made(Stmt::For), nothing = made(Stmt::Block);
        if (accept(";")) s->list.push_back(nothing);
        else if (statement_is_declaration()) s->list.push_back(parse_declaration());
        else s->list.push_back(parse_simple()), expect(";");
        if (peek() != ";") s->cond = parse_ternary();
        expect(";");
        s->list.push_back(peek() == ")" ? nothing : parse_simple());
        expect(")");
        s->then_part = parse_statement();
        return s;
    }
    virtual std::shared_ptr<Stmt> parse_statement()
    {
        const Deeper deeper(depth);
        if (accept(";")) { auto s = std::make_shared<Stmt>(); s->kind = Stmt::Block; return s; }
        if (peek() == "{") return parse_block();
        if (accept("[")) { // [unroll], [loop], [branch], [unroll(4)]: hints
            const std::string hint = expect_ident();
            if (peek() == "(") skip("(", ")");
            expect("]");
            return parse_statement();
        }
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
        if (accept("while")) {
            auto s = made(Stmt::While);
            expect("(");
            s->cond = parse_ternary();
            expect(")");
            s->then_part = parse_statement();
            return s;
        }
        if (accept("do")) {
            auto s = made(Stmt::DoWhile);
            s->then_part = parse_statement();
            expect("while"), expect("(");
            s->cond = parse_ternary();
            expect(")"), expect(";");
            return s;
        }
        for (const auto &[word, kind] : {std::pair<const char *, Stmt::Kind>{"break", Stmt::Break}, {"continue", Stmt::Continue}, {"discard", Stmt::Discard}})
            if (accept(word)) return expect(";"), made(kind);
        if (statement_is_declaration()) return parse_declaration();
        auto s = parse_simple();
        expect(";");
        return s;
    }
    // One or more constants, samplers or textures of a type, to the semicolon.
    void parse_globals(const Type &type, const Global &like)
    {
        do {
            Global g = like;
            g.type = type;
            g.name = expect_ident();
            parse_array(g.type, true);
            while (accept(":")) {
                if (peek() != "register") { g.semantic = expect_ident(); continue; } // it says something to an effect alone
                char kind = 0;
                g.reg_index = parse_register(kind, g.space);
                g.reg_type = kind;
            }
            if (peek() == "<") g.notes_at = p, skip("<", ">"); // for tools
            if (accept("=")) {
                const bool states = peek() == "{" || peek(1) == "{";
                if (g.type.is_object() && (states || !g.fixed || !keeps_letters())) { // sampler_state { ... } is for an effect; the program sets the states of a shader alone
                    g.object_at = p;
                    if (states) p += peek() != "{", skip("{", "}");
                    else while (peek() != ";" && !end()) ++p; // a text, or a shader
                } else g.init = peek() == "{" ? parse_init_list() : parse_ternary();
            }
            if (g.type.elements < 0 && g.type.is_object() && keeps_letters()) g.type.elements = NO_BOUND;
            if (g.type.elements < 0) {
                if (!g.init || g.init->kind != Expr::InitList || g.init->args.empty()) throw std::runtime_error("shader: " + g.name + " has no size");
                g.type.elements = (int)g.init->args.size();
            }
            program.globals.push_back(g);
        } while (accept(","));
        expect(";");
    }
    virtual bool parse_other() { return false; } // what only another model has, outside of functions
    Program run()
    {
        while (!end()) {
            if (accept(";") || parse_other()) continue;
            if (is_technique(peek())) { // the passes of an effect are not the shader's
                program.techniques.push_back(p);
                while (!end() && peek() != "{") { if (peek() == "<") skip("<", ">"); else ++p; }
                skip("{", "}");
                continue;
            }
            Global like;
            for (bool more = true; more;) {
                if (accept("static")) like.fixed = true;
                else if (accept("shared")) like.shared = true;
                else more = accept("uniform") || accept("extern") || accept("inline") || accept("volatile") || accept("const");
            }
            like.type_at = p;
            const Type type = parse_type();
            if (accept(";")) continue; // a struct alone
            if (peek(1) == "(") {
                const std::string name = expect_ident();
                parse_function_rest(type, name);
            } else parse_globals(type, like);
        }
        return program;
    }
};

}
}

#include "hlsl_front10.h"

namespace hlsl {
namespace {

struct Uses { // what an entry point names, by way of the functions that it calls
    const Program &program;
    std::set<std::string> names, functions;

    void in(const Expr *e)
    {
        if (!e) return;
        if (e->kind == Expr::Ident && names.insert(e->text).second)
            for (const Global &g : program.globals) if (g.fixed && g.name == e->text) in(g.init.get());
        if (e->kind == Expr::Call) call(e->text);
        for (const auto &arg : e->args) in(arg.get());
    }
    void in(const Stmt *s)
    {
        if (!s) return;
        in(s->expr.get()), in(s->cond.get()), in(s->init.get()), in(s->then_part.get()), in(s->else_part.get());
        for (const auto &child : s->list) in(child.get());
    }
    void call(const std::string &name)
    {
        if (!functions.insert(name).second) return;
        for (const Function &f : program.named(name)) in(f.body.get());
    }
};

}

void place_globals(Program &program, const std::string &entry)
{
    Uses uses{program, {}, {}};
    uses.call(entry);
    // A uniform parameter of the entry point is a constant that the program sets, with a $ before its name in the constant table.
    const std::vector<Function> &found = program.named(entry);
    for (size_t i = 0; !found.empty() && i < found[0].params.size(); ++i) {
        const Param &param = found[0].params[i];
        if (!param.uniform && !param.type.is_object()) continue;
        if (!uses.names.count(param.name)) continue;
        Global g;
        g.type = param.type, g.name = "$" + param.name, g.reg_type = param.reg_type, g.reg_index = param.reg_index, g.init = param.init;
        program.globals.push_back(g);
        uses.names.insert(g.name);
    }
    std::set<std::pair<int, int>> taken;
    for (const Global &g : program.globals)
        for (int i = 0; g.reg_type && i < program.registers(g.type); ++i) taken.insert({g.reg_type, g.reg_index + i});
    for (Global &g : program.globals) {
        g.used = uses.names.count(g.name);
        if (g.reg_type || g.fixed || g.type.kind == Type::Texture || !g.used) continue;
        const int kind = g.type.kind == Type::Sampler ? 's' : 'c', count = program.registers(g.type);
        int at = 0;
        for (int i = 0; i < count;) {
            if (taken.count({kind, at + i})) at += i + 1, i = 0;
            else ++i;
        }
        g.reg_type = kind;
        g.reg_index = at;
        for (int i = 0; i < count; ++i) taken.insert({kind, at + i});
    }
}

// With the numbers of the lines when `files` is there: it gets the names of the files that "#line 1 \"name\"" tells of.
static std::vector<std::string> preprocessed(const std::string &source, std::vector<std::string> *files)
{
    const bool with_lines = files != nullptr;
    const std::string clean = strip_comments(without_joined_lines(source));
    Preprocessor pp;
    if (!with_lines) pp.macros["DIRECT3D_VERSION"].body = {"0x900"}; // D3DX says so to every text ("Compiler Reference", predefined)
    std::vector<std::string> words;
    std::string text; // since the last macro: it means what the macros mean here
    const auto work_out = [&] {
        const std::vector<std::string> part = pp.expand(lex(text));
        words.insert(words.end(), part.begin(), part.end());
        text.clear();
    };
    struct Condition { bool parent, taken; };
    std::vector<Condition> stack;
    bool active = true;
    int number = 0, file = 0;
    for (size_t start = 0; start < clean.size();) {
        const size_t end = std::min(clean.find('\n', start), clean.size());
        const std::string raw = clean.substr(start, end - start), line = trim(raw);
        start = end + 1;
        ++number;
        if (line.empty() || line[0] != '#') {
            if (active && with_lines && !line.empty()) text += LINE_MARK + std::to_string(file * LINES + number) + " ";
            if (active) text += raw + '\n';
            continue;
        }
        const std::string rest = trim(line.substr(1));
        size_t space = 0;
        while (space < rest.size() && std::isalpha(static_cast<unsigned char>(rest[space]))) ++space;
        const std::string directive = rest.substr(0, space), tail = trim(rest.substr(space));
        if (directive == "ifdef" || directive == "ifndef" || directive == "if") {
            const bool yes = active && (directive == "if" ? condition_holds(pp, tail) : (pp.macros.count(tail) != 0) == (directive == "ifdef"));
            stack.push_back({active, yes});
            active = yes;
        } else if (directive == "else" || directive == "elif") {
            if (stack.empty()) throw std::runtime_error("shader: #" + directive + " without #if");
            Condition &c = stack.back();
            active = c.parent && !c.taken && (directive == "else" || condition_holds(pp, tail));
            c.taken = c.taken || active;
        } else if (directive == "endif") {
            if (stack.empty()) throw std::runtime_error("shader: #endif without #if");
            active = stack.back().parent;
            stack.pop_back();
        } else if (!active) continue;
        else if (directive == "define") work_out(), define(pp, tail);
        else if (directive == "undef") work_out(), pp.macros.erase(tail);
        else if (directive == "pragma" && with_lines && tail.compare(0, 11, "pack_matrix") == 0) text += LINE_MARK + std::string(tail.find("row") != std::string::npos ? "rows " : "columns ");
        else if (directive == "line" && with_lines) {
            number = std::atoi(tail.c_str()) - 1;
            const size_t quote = tail.find('"'), last = tail.rfind('"');
            const std::string name = quote < last ? tail.substr(quote + 1, last - quote - 1) : "";
            file = (int)(std::find(files->begin(), files->end(), name) - files->begin());
            if (file == (int)files->size()) files->push_back(name);
        } else if (directive == "error") throw std::runtime_error("shader: #error " + tail);
        else if (directive == "include") throw std::runtime_error("shader: #include " + tail + " cannot be read here");
    }
    work_out();
    return words;
}

std::vector<std::string> preprocess(const std::string &source) { return preprocessed(source, nullptr); }
std::string preprocessed_text(const std::string &source)
{
    std::string all;
    for (const std::string &word : preprocess(source)) all += word, all += word == ";" || word == "{" || word == "}" ? '\n' : ' ';
    return all;
}

Program parse_program(const std::vector<std::string> &tokens)
{
    Parser parser(tokens);
    return parser.run();
}
std::string line_name(const std::vector<std::string> &files, int line)
{
    const size_t file = (size_t)(line / LINES);
    return (file && file < files.size() && !files[file].empty() ? files[file] + ", " : "") + "line " + std::to_string(line % LINES) + ": ";
}
Program parse_program10(const std::string &source)
{
    std::vector<int> lines;
    std::vector<bool> by_rows;
    std::vector<std::string> files = {""};
    const std::vector<std::string> words = without_marks(preprocessed(source, &files), lines, by_rows);
    Parser10 parser(words, lines, by_rows);
    try {
        Program program = parser.run();
        return program.files = files, program;
    } catch (const std::exception &e) {
        throw std::runtime_error(line_name(files, parser.line()) + e.what());
    }
}
std::vector<std::pair<std::string, std::shared_ptr<Expr>>> parse_steps(const std::string &text)
{
    const std::vector<std::string> words = lex(text);
    Parser10 parser(words, {}, {});
    std::vector<std::pair<std::string, std::shared_ptr<Expr>>> steps;
    do {
        std::string name;
        if (parser.peek(1) == "=") name = parser.peek(), parser.p += 2;
        steps.push_back({name, parser.parse_ternary()});
    } while (parser.accept(";"));
    return steps;
}

}
