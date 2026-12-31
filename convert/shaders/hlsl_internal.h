// The syntax tree and preprocessor output the small HLSL compiler works from.
#ifndef CONVERT_HLSL_INTERNAL_H
#define CONVERT_HLSL_INTERNAL_H

#include <cstdint>
#include <map>
#include <memory>
#include <stdexcept>
#include <string>
#include <vector>

namespace hlsl {

constexpr int NO_BOUND = 0x7fffffff; // elements of an array of textures or buffers that has as many as the program likes: Texture2D t[]

struct Type {
    enum Kind { Void, Float, Bool, Int, Sampler, Texture } kind = Float;
    int comps = 1;
    int rows = 0;     // of a matrix, whose columns are comps
    int elements = 0; // of an array
    std::string name; // struct name
    // For models 4 and 5 alone, which the parser of hlsl_front10.h fills in.
    bool is_unsigned = false, by_rows = false;
    std::string object;       // Texture2D, SamplerState, ...
    std::shared_ptr<Type> of; // what one of its elements is
    bool is_struct() const { return kind == Float && !name.empty(); }
    bool is_object() const { return kind == Sampler || kind == Texture; }
    bool is_vector() const { return !elements && !rows && !is_struct() && !is_object() && kind != Void; } // or a single number
    Type element() const { Type t = *this; t.elements = 0; return t; }
    bool operator==(const Type &o) const { return kind == o.kind && comps == o.comps && rows == o.rows && elements == o.elements && name == o.name && is_unsigned == o.is_unsigned && object == o.object; }
};
inline Type scalar_type(int comps) { Type t; t.kind = Type::Float; t.comps = comps; return t; }
inline Type struct_type(const std::string &name) { Type t; t.kind = Type::Float; t.comps = 0; t.name = name; return t; }

struct Expr {
    enum Kind { Literal, Ident, Field, Index, Call, Cast, Unary, Binary, Ternary, InitList, Assign } kind = Literal;
    std::string text;      // identifier, operator, field or call name
    Type type;             // of a cast, and of a constructor: a call without a name
    float number = 0;
    bool is_int = false;
    std::vector<std::shared_ptr<Expr>> args;
    int line = 0;
};
struct Stmt {
    enum Kind { Block, Var, Assign, ExprStmt, Return, If, For, While, DoWhile, Break, Continue, Discard, Switch, Case } kind = Block;
    std::vector<std::shared_ptr<Stmt>> list; // of a block; of a for loop: what is done before it and after each turn
    Type type;
    std::string name;      // variable name
    std::string op;        // assignment operator
    std::shared_ptr<Expr> expr, cond, init;
    std::shared_ptr<Stmt> then_part, else_part;
    int line = 0;
};
struct Field {
    Type type;
    std::string name;
    std::string semantic;
    int semantic_index = 0;
    std::string how; // nointerpolation, linear, ... with a space behind each
};
struct StructDef {
    std::string name;
    std::vector<Field> fields;
};
struct Param {
    Type type;
    std::string name, semantic;
    int semantic_index = 0;
    bool in = true, out = false, uniform = false;
    int reg_type = 0, reg_index = 0; // that its text names, as in Global
    std::shared_ptr<Expr> init;
    std::string how; // as in Field, and what a geometry shader is given: triangle, line, ...
};
struct Function {
    Type ret;
    std::string name;
    std::string semantic;
    int semantic_index = 0;
    std::vector<Param> params;
    std::shared_ptr<Stmt> body;
    std::map<std::string, std::vector<std::shared_ptr<Expr>>> hints; // numthreads(8, 8, 1), ...
};
struct Global {
    Type type;
    std::string name;
    int reg_type = 0; // 'c' or 's', and 0 for one that the entry point does not need
    int reg_index = 0;
    uint32_t space = 0; // of registers
    bool fixed = false; // static: no program can set it, its value is the text's
    bool used = false;  // by the entry point
    std::shared_ptr<Expr> init;
    // For effects: places among the words of the text, of its type, its notes < ... > and the first value of an object, or 0.
    size_t type_at = 0, notes_at = 0, object_at = 0;
    bool shared = false;
    std::string semantic;
    // For models 4 and 5: the cbuffer that it is in, and the place in it that the text names, in bytes; and groupshared.
    int block = -1, offset = -1;
    bool of_group = false;
};
struct ConstantBlock { // cbuffer and tbuffer
    std::string name;
    bool texture = false;
    int reg_index = -1; // that the text names
    uint32_t space = 0;
    bool typed = false; // ConstantBuffer<T>: its one variable has the same name
    int elements = 0;   // of an array of them
};
struct Program {
    std::map<std::string, StructDef> structs;
    std::vector<Global> globals;
    std::vector<ConstantBlock> blocks;
    std::vector<std::string> files;  // that the line numbers tell of; the first is the text itself, without a name
    std::vector<size_t> techniques; // where each begins, among the words
    std::map<std::string, std::vector<Function>> functions; // of one name there can be more, with different parameters

    const std::vector<Function> &named(const std::string &name) const
    {
        static const std::vector<Function> none;
        const auto found = functions.find(name);
        return found == functions.end() ? none : found->second;
    }

    // How many registers a value takes: one for a number or vector, one for each column of a matrix, and arrays and structs one
    // part after another. Constants lie like that in a Direct3D 9 shader, and the compiler keeps every value the same way.
    int registers(const Type &t) const
    {
        long count = 1;
        if (t.is_struct()) {
            count = 0;
            for (const Field &f : structs.at(t.name).fields) count += registers(f.type);
        } else if (t.rows) count = t.comps;
        count *= t.elements ? t.elements : 1;
        if (count > 4096) throw std::runtime_error("shader: a value of more than 4096 registers");
        return (int)count;
    }
};

std::vector<std::string> preprocess(const std::string &source);
std::string preprocessed_text(const std::string &source); // the same as one text
Program parse_program(const std::vector<std::string> &tokens);
// The same for models 4 and 5, whose language has more in it. An error names its line; line numbers of the second file and so on begin at LINES.
constexpr int LINES = 1 << 20;
std::string line_name(const std::vector<std::string> &files, int line); // "file, line 5: "
Program parse_program10(const std::string &source);
// "a = x * x; a + 1": the name that each step gives its value, and what it is.
std::vector<std::pair<std::string, std::shared_ptr<Expr>>> parse_steps(const std::string &text);
// Gives a register to each constant and sampler that the entry point uses and the text gives none.
void place_globals(Program &program, const std::string &entry);
// The first value of a constant, four numbers for each of its registers. False: it has none, or none that is known here.
bool first_value(const Program &program, const Global &global, std::vector<float> &value);

}

#endif
