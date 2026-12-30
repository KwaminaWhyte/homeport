// What the language of shader models 4 and 5 has beside that of models 2 and 3: cbuffer, textures and buffers as objects with functions of
// their own, whole numbers with their operators, assignments inside expressions, switch and [numthreads(8, 8, 1)].
#ifndef CONVERT_HLSL_FRONT10_H
#define CONVERT_HLSL_FRONT10_H

namespace hlsl {
namespace {

std::vector<std::string> without_marks(const std::vector<std::string> &marked, std::vector<int> &lines, std::vector<bool> &by_rows)
{
    std::vector<std::string> words;
    int line = 0;
    bool rows = false;
    for (const std::string &w : marked) {
        if (!is_line_mark(w)) words.push_back(w), lines.push_back(line), by_rows.push_back(rows);
        else if (std::isdigit(static_cast<unsigned char>(w[1]))) line = std::atoi(w.c_str() + 1);
        else rows = w[1] == 'r';
    }
    return words;
}

struct Parser10 : Parser {
    const std::vector<int> lines;
    const std::vector<bool> by_rows;
    std::map<std::string, Type> typedefs;
    std::map<std::string, std::vector<std::shared_ptr<Expr>>> hints; // for the function that comes next

    Parser10(const std::vector<std::string> &words, const std::vector<int> &of, const std::vector<bool> &rows) : Parser(words), lines(of), by_rows(rows) {}
    int line() const { return lines.empty() ? 0 : lines[std::min(p, lines.size() - 1)]; }
    bool keeps_letters() const override { return true; }

    // -- Types ------------------------------------------------------------------------------------------------

    static bool is_buffer_type(const std::string &name)
    {
        static const std::set<std::string> names = {"Buffer", "Texture1D", "Texture1DArray", "Texture2D", "Texture2DArray", "Texture2DMS", "Texture2DMSArray", "Texture3D", "TextureCube", "TextureCubeArray",
            "StructuredBuffer", "ByteAddressBuffer", "RWBuffer", "RWTexture1D", "RWTexture1DArray", "RWTexture2D", "RWTexture2DArray", "RWTexture3D", "RWStructuredBuffer", "RWByteAddressBuffer",
            "AppendStructuredBuffer", "ConsumeStructuredBuffer", "PointStream", "LineStream", "TriangleStream"};
        return names.count(name) != 0;
    }
    static bool simple_type(std::string name, Type &type)
    {
        bool is_unsigned = false;
        const auto starts = [&](const char *with, const char *means) {
            if (name.compare(0, std::strlen(with), with)) return;
            name = means + name.substr(std::strlen(with));
        };
        if (name == "SamplerState" || name == "SamplerComparisonState" || name == "sampler") {
            type = scalar_type(1), type.kind = Type::Sampler, type.object = name == "sampler" ? "SamplerState" : name;
            return true;
        }
        // The small ones are allowed to have 32 bits ("Using HLSL minimum precision").
        starts("min16float", "float"), starts("min10float", "float"), starts("min16int", "int"), starts("min12int", "int"), starts("min16uint", "uint"), starts("dword", "uint"), starts("DWORD", "uint");
        is_unsigned = name.compare(0, 4, "uint") == 0;
        if (!number_type(name, type)) return false;
        type.is_unsigned = is_unsigned;
        return true;
    }
    bool is_type_start(const std::string &tok) const override
    {
        Type any;
        return tok == "void" || tok == "unsigned" || tok == "row_major" || tok == "column_major" || tok == "snorm" || tok == "unorm" || tok == "vector" || tok == "matrix" || program.structs.count(tok) || typedefs.count(tok) || simple_type(tok, any) || is_buffer_type(tok) || tok == "ConstantBuffer";
    }
    Type parse_type() override
    {
        bool rows = p < by_rows.size() && by_rows[p], is_unsigned = false;
        for (bool more = true; more;) {
            if (accept("row_major")) rows = true;
            else if (accept("column_major")) rows = false;
            else if (accept("unsigned")) is_unsigned = true;
            else more = accept("const") || accept("inline") || accept("precise") || accept("snorm") || accept("unorm");
        }
        if (peek() == "struct") return parse_struct();
        const std::string name = expect_ident();
        Type type;
        if (program.structs.count(name)) return struct_type(name);
        const auto known = typedefs.find(name);
        if (known != typedefs.end()) return known->second;
        if (name.compare(0, 6, "double") == 0) throw std::runtime_error("double is not supported yet");
        if ((name == "vector" || name == "matrix") && accept("<")) { // vector<float, 3>, matrix<float, 4, 3>
            const Type of = parse_type();
            type = of;
            expect(",");
            if (name == "matrix") type.rows = (int)whole_number(*parse_primary()), expect(",");
            type.comps = (int)whole_number(*parse_primary());
            expect(">");
            if (!of.is_vector() || type.comps < 1 || type.comps > 4 || type.rows < 0 || type.rows > 4) throw std::runtime_error("a " + name + " of another size");
            return type.by_rows = rows, type;
        }
        if (name == "vector") return scalar_type(4);
        if (name == "matrix") return type = scalar_type(4), type.rows = 4, type.by_rows = rows, type;
        if (simple_type(name, type)) {
            if (is_unsigned) type.is_unsigned = true;
            if (type.rows) type.by_rows = rows;
            return type;
        }
        if (name == "void") { type.kind = Type::Void; type.comps = 0; return type; }
        if (name == "ConstantBuffer") { // as a value it is what lies in it
            expect("<"), type = parse_type(), expect(">");
            if (!type.is_struct()) throw std::runtime_error("ConstantBuffer<> needs a struct");
            return type;
        }
        if (!is_buffer_type(name)) throw std::runtime_error("unknown type '" + name + "'");
        type = scalar_type(1);
        type.kind = Type::Texture, type.object = name;
        Type of = scalar_type(4);
        if (accept("<")) {
            of = parse_type();
            if (accept(",")) (void)whole_number(*parse_primary()); // how many samples each pixel has: the program's texture says so too
            expect(">");
        }
        type.of = std::make_shared<Type>(of);
        return type;
    }
    bool says_how(std::string &how) override
    {
        for (const char *word : {"sample", "precise", "point", "line", "triangle", "lineadj", "triangleadj"}) if (accept(word)) return how += std::string(word) + " ", true;
        return Parser::says_how(how);
    }
    int parse_register(char &kind, uint32_t &space) override // register(t0), register(ps_5_0, t0), register(t0, space1), register(space1)
    {
        const auto in_space = [&](const std::string &where) {
            if (where.compare(0, 5, "space") || where.size() < 6 || where.find_first_not_of("0123456789", 5) != std::string::npos) throw std::runtime_error("a register space named " + where);
            space = (uint32_t)std::strtoul(where.c_str() + 5, nullptr, 10);
        };
        expect("register"), expect("(");
        std::string name = expect_ident();
        if (name.size() > 3 && name[2] == '_' && accept(",")) name = expect_ident();
        if (name.compare(0, 5, "space") == 0) return in_space(name), expect(")"), kind = 0, -1; // the compiler picks the register
        if (accept(",")) in_space(expect_ident());
        expect(")");
        kind = (char)std::tolower((unsigned char)name[0]);
        if (name.size() < 2 || !std::isdigit((unsigned char)name[1])) throw std::runtime_error("a register named " + name);
        return std::atoi(name.c_str() + 1);
    }

    // -- Expressions ------------------------------------------------------------------------------------------

    static std::shared_ptr<Expr> made_expr(Expr::Kind kind, const std::string &text, std::vector<std::shared_ptr<Expr>> args, int line)
    {
        auto e = std::make_shared<Expr>();
        e->kind = kind, e->text = text, e->args = std::move(args), e->line = line;
        return e;
    }
    static std::shared_ptr<Expr> one()
    {
        auto e = std::make_shared<Expr>();
        e->text = "1", e->number = 1, e->is_int = true;
        return e;
    }
    // The operator that comes next, and how many words it takes: << and &= are two of them.
    std::string next_operator(size_t &words) const
    {
        const std::string &a = peek(), &b = peek(1);
        words = 1;
        if ((a == "<" && b == "<") || (a == ">" && b == ">")) {
            words = 2;
            return peek(2) == "=" ? words = 3, a + b + "=" : a + b;
        }
        if ((a == "<" && b == "<=") || (a == ">" && b == ">=") || ((a == "&" || a == "|" || a == "^") && b == "=")) return words = 2, a + b;
        return a;
    }
    static int strength(const std::string &op)
    {
        static const std::vector<std::set<std::string>> levels = {{"||"}, {"&&"}, {"|"}, {"^"}, {"&"}, {"==", "!="}, {"<", ">", "<=", ">="}, {"<<", ">>"}, {"+", "-"}, {"*", "/", "%"}};
        for (size_t i = 0; i < levels.size(); ++i) if (levels[i].count(op)) return (int)i;
        return -1;
    }
    std::shared_ptr<Expr> of_strength(int least)
    {
        auto left = parse_unary();
        for (;;) {
            size_t words = 0;
            const std::string op = next_operator(words);
            const int is = strength(op), at = line();
            if (is < least || is < 0) return left;
            p += words;
            left = made_expr(Expr::Binary, op, {left, of_strength(is + 1)}, at);
        }
    }
    std::shared_ptr<Expr> parse_or() override { return of_strength(0); }
    std::shared_ptr<Expr> parse_ternary() override
    {
        static const std::set<std::string> assigning = {"=", "+=", "-=", "*=", "/=", "%=", "&=", "|=", "^=", "<<=", ">>="};
        const Deeper deeper(depth);
        const int at = line();
        auto left = parse_or();
        if (accept("?")) {
            auto yes = parse_ternary();
            expect(":");
            return made_expr(Expr::Ternary, "?", {left, yes, parse_ternary()}, at);
        }
        size_t words = 0;
        const std::string op = next_operator(words);
        if (!assigning.count(op)) return left;
        p += words;
        return made_expr(Expr::Assign, op, {left, peek() == "{" ? parse_init_list() : parse_ternary()}, at);
    }
    std::shared_ptr<Expr> parse_unary() override
    {
        const Deeper deeper(depth);
        const int at = line();
        for (const char *op : {"-", "!", "+", "~"}) if (accept(op)) return made_expr(Expr::Unary, op, {parse_unary()}, at);
        for (const char *op : {"++", "--"}) if (accept(op)) return made_expr(Expr::Assign, op[0] == '+' ? "+=" : "-=", {parse_unary(), one()}, at);
        return parse_postfix();
    }
    std::shared_ptr<Expr> parse_postfix() override
    {
        const int at = line();
        auto e = parse_primary();
        e->line = at;
        for (;;) {
            if (accept(".")) {
                const std::string name = expect_ident();
                e = made_expr(Expr::Field, name, {e}, at);
                if (!accept("(")) continue;
                e->kind = Expr::Call, e->text = "." + name; // a function of an object: the object is its first argument
                if (!accept(")")) {
                    do e->args.push_back(parse_ternary()); while (accept(","));
                    expect(")");
                }
            } else if (accept("[")) {
                auto index = parse_ternary();
                expect("]");
                e = made_expr(Expr::Index, "", {e, index}, at);
            } else if (peek() == "++" || peek() == "--") {
                e = made_expr(Expr::Assign, t[p++], {e, one()}, at); // its value is that of before
            } else return e;
        }
    }

    // -- Statements -------------------------------------------------------------------------------------------

    std::shared_ptr<Stmt> parse_simple() override
    {
        auto all = made(Stmt::Block);
        all->name = "names"; // no block of its own
        do {
            auto s = made(Stmt::ExprStmt);
            s->line = line();
            s->expr = parse_ternary();
            all->list.push_back(s);
        } while (accept(","));
        return all->list.size() == 1 ? all->list[0] : all;
    }
    std::shared_ptr<Stmt> parse_statement() override
    {
        std::string hint;
        while (peek() == "[") hint += parse_hint().first + " ";
        const int at = line();
        std::shared_ptr<Stmt> s;
        if (accept("switch")) {
            s = made(Stmt::Switch);
            expect("("), s->cond = parse_ternary(), expect(")");
            s->then_part = parse_block();
        } else if (accept("case")) s = made(Stmt::Case), s->expr = parse_ternary(), expect(":");
        else if (accept("default")) s = made(Stmt::Case), expect(":");
        else s = Parser::parse_statement();
        s->line = at;
        if (!hint.empty()) s->name = hint;
        return s;
    }
    std::pair<std::string, std::vector<std::shared_ptr<Expr>>> parse_hint()
    {
        expect("[");
        std::pair<std::string, std::vector<std::shared_ptr<Expr>>> hint;
        hint.first = expect_ident();
        if (accept("(") && !accept(")")) {
            do {
                if (peek()[0] == '"') hint.second.push_back(made_expr(Expr::Ident, t[p++], {}, line()));
                else hint.second.push_back(parse_ternary());
            } while (accept(","));
            expect(")");
        }
        expect("]");
        return hint;
    }

    // -- Outside of functions ---------------------------------------------------------------------------------

    // A function of a struct gets the struct as its first parameter, "this", and names the fields as parts of it.
    struct Method { std::string of, name; };
    std::vector<Method> methods; // of structs that are not complete yet
    bool parse_method(const std::string &of, const Type &ret) override
    {
        if (peek(1) != "(") return false;
        const std::string name = expect_ident();
        parse_function_rest(ret, of + "::" + name);
        accept(";");
        return methods.push_back({of, name}), true;
    }
    Type parse_struct() override
    {
        const Type type = Parser::parse_struct();
        std::set<std::string> fields, others;
        for (const Field &f : program.structs[type.name].fields) fields.insert(f.name);
        for (const Method &m : methods) if (m.of == type.name) others.insert(m.name);
        for (const std::string &name : others) for (Function &f : program.functions[type.name + "::" + name]) {
            std::set<std::string> own;
            Param self;
            self.type = type, self.name = "this", self.out = true;
            for (const Param &p : f.params) own.insert(p.name);
            names_in(f.body.get(), own);
            f.params.insert(f.params.begin(), self);
            of_struct(f.body.get(), fields, others, own);
        }
        methods.erase(std::remove_if(methods.begin(), methods.end(), [&](const Method &m) { return m.of == type.name; }), methods.end());
        return type;
    }
    static void names_in(const Stmt *s, std::set<std::string> &own)
    {
        if (!s) return;
        if (s->kind == Stmt::Var) own.insert(s->name);
        for (const auto &part : s->list) names_in(part.get(), own);
        names_in(s->then_part.get(), own), names_in(s->else_part.get(), own);
    }
    static void of_struct(Expr *e, const std::set<std::string> &fields, const std::set<std::string> &others, const std::set<std::string> &own)
    {
        if (!e) return;
        for (const auto &arg : e->args) of_struct(arg.get(), fields, others, own);
        const auto self = made_expr(Expr::Ident, "this", {}, e->line);
        if (e->kind == Expr::Ident && fields.count(e->text) && !own.count(e->text)) e->kind = Expr::Field, e->args = {self};
        else if (e->kind == Expr::Call && others.count(e->text)) e->text = "." + e->text, e->args.insert(e->args.begin(), self);
    }
    static void of_struct(Stmt *s, const std::set<std::string> &fields, const std::set<std::string> &others, const std::set<std::string> &own)
    {
        if (!s) return;
        for (Expr *e : {s->expr.get(), s->cond.get(), s->init.get()}) of_struct(e, fields, others, own);
        for (const auto &part : s->list) of_struct(part.get(), fields, others, own);
        of_struct(s->then_part.get(), fields, others, own), of_struct(s->else_part.get(), fields, others, own);
    }
    void parse_function_rest(const Type &ret, const std::string &name) override
    {
        Parser::parse_function_rest(ret, name);
        const auto found = program.functions.find(name);
        if (found != program.functions.end() && !hints.empty()) found->second.back().hints = hints;
        hints.clear();
    }
    void parse_block_of_constants(bool texture)
    {
        ConstantBlock block;
        block.name = expect_ident(), block.texture = texture;
        if (accept(":")) {
            char kind = 0;
            block.reg_index = parse_register(kind, block.space);
            if (kind && kind != (texture ? 't' : 'b')) throw std::runtime_error("a cbuffer lies in a b register");
        }
        expect("{");
        while (!accept("}")) {
            std::string how;
            while (says_how(how)) {}
            const Type type = parse_type();
            if (type.is_object()) throw std::runtime_error("a texture or sampler inside a cbuffer is not supported yet");
            do {
                Global g;
                g.type = type, g.name = expect_ident(), g.block = (int)program.blocks.size();
                parse_array(g.type);
                while (accept(":")) {
                    if (!accept("packoffset")) { expect_ident(); continue; }
                    expect("(");
                    const std::string at = expect_ident();
                    g.offset = 16 * std::atoi(at.c_str() + 1);
                    if (accept(".")) g.offset += 4 * (int)std::string("xyzw").find(expect_ident()[0]);
                    expect(")");
                }
                if (accept("=")) g.init = peek() == "{" ? parse_init_list() : parse_ternary();
                program.globals.push_back(g);
            } while (accept(","));
            expect(";");
        }
        program.blocks.push_back(block);
    }
    // ConstantBuffer<T> name[2] : register(b0, space1); is a cbuffer with one variable of the same name.
    void parse_typed_constants()
    {
        const Type type = parse_type();
        do {
            ConstantBlock block;
            Global g;
            Type many = type;
            g.type = type, g.name = expect_ident(), g.block = (int)program.blocks.size();
            parse_array(many, true);
            block.name = g.name, block.typed = true, block.elements = many.elements < 0 ? NO_BOUND : many.elements;
            while (accept(":")) {
                char kind = 0;
                block.reg_index = parse_register(kind, block.space);
                if (kind && kind != 'b') throw std::runtime_error("a ConstantBuffer lies in a b register");
            }
            program.globals.push_back(g), program.blocks.push_back(block);
        } while (accept(","));
        expect(";");
    }
    bool parse_other() override
    {
        size_t before = 0;
        while (peek(before) == "uniform" || peek(before) == "extern" || peek(before) == "const") ++before;
        if (peek(before) == "ConstantBuffer") return p += before, parse_typed_constants(), true;
        if (peek() == "[") {
            auto hint = parse_hint();
            return hints[hint.first] = hint.second, true;
        }
        if (peek() == "cbuffer" || peek() == "tbuffer") {
            const bool texture = t[p++] == "tbuffer";
            return parse_block_of_constants(texture), true;
        }
        if (accept("typedef")) {
            Type type = parse_type();
            const std::string name = expect_ident();
            parse_array(type), expect(";");
            return typedefs[name] = type, true;
        }
        if (accept("groupshared")) {
            Global like;
            like.of_group = true;
            const Type type = parse_type();
            parse_globals(type, like);
            return true;
        }
        // States and passes are an effect's, not the shader's.
        static const std::set<std::string> states = {"SamplerState", "SamplerComparisonState", "BlendState", "DepthStencilState", "RasterizerState"};
        const bool effect = peek() == "technique10" || peek() == "technique11" || peek() == "fxgroup";
        if (effect || (states.count(peek()) && is_ident(peek(1)) && (peek(2) == "{" || (peek(2) == ":" && peek(7) == "{")))) {
            if (peek().compare(0, 7, "Sampler") == 0) {
                Global g;
                g.type = parse_type(), g.name = expect_ident();
                if (accept(":")) { char kind = 0; g.reg_index = parse_register(kind, g.space), g.reg_type = kind; }
                program.globals.push_back(g);
            } else while (!end() && peek() != "{") ++p;
            skip("{", "}");
            return true;
        }
        for (const char *word : {"interface", "class", "namespace", "template"}) if (peek() == word) throw std::runtime_error(std::string(word) + " is not supported yet");
        return false;
    }
};

}
}

#endif
