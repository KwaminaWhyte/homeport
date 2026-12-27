// The syntax tree and preprocessor output the small HLSL compiler works from.
#ifndef CONVERT_HLSL_INTERNAL_H
#define CONVERT_HLSL_INTERNAL_H

#include <map>
#include <memory>
#include <string>
#include <vector>

namespace hlsl {

struct Type {
    enum Kind { Void, Float, Bool, Int, Sampler } kind = Float;
    int comps = 1;
    std::string name; // struct name
    bool is_struct() const { return kind == Float && !name.empty(); }
    int size() const { return kind == Void || is_struct() ? 0 : comps; }
};
inline Type scalar_type(int comps) { Type t; t.kind = Type::Float; t.comps = comps; return t; }
inline Type struct_type(const std::string &name) { Type t; t.kind = Type::Float; t.comps = 0; t.name = name; return t; }
inline Type bool_type() { Type t; t.kind = Type::Bool; t.comps = 1; return t; }
inline Type int_type() { Type t; t.kind = Type::Int; t.comps = 1; return t; }
inline Type sampler_type() { Type t; t.kind = Type::Sampler; t.comps = 1; return t; }

struct Expr {
    enum Kind { Literal, Ident, Field, Call, Unary, Binary, Ternary, InitList } kind = Literal;
    std::string text;      // identifier, operator, field or call name
    float number = 0;
    bool is_int = false;
    int int_value = 0;
    std::vector<std::shared_ptr<Expr>> args;
};
struct Stmt {
    enum Kind { Block, Var, Assign, ExprStmt, Return, If, For, Break } kind = Block;
    std::vector<std::shared_ptr<Stmt>> list;
    Type type;
    std::string name;      // variable name
    std::string op;        // assignment operator
    std::shared_ptr<Expr> expr, cond, init;
    std::shared_ptr<Stmt> then_part, else_part;
    // A counted for loop: int name = init; name < count; name++
    std::string for_var;
    bool for_post = false;
};
struct Field {
    Type type;
    std::string name;
    std::string semantic;
    int semantic_index = 0;
};
struct StructDef {
    std::string name;
    std::vector<Field> fields;
};
struct Param { Type type; std::string name; };
struct Function {
    Type ret;
    std::string name;
    std::string semantic;
    int semantic_index = 0;
    std::vector<Param> params;
    std::shared_ptr<Stmt> body;
};
struct Global {
    Type type;
    std::string name;
    int reg_type = 0; // 'c' or 's'
    int reg_index = 0;
};
struct Program {
    std::map<std::string, StructDef> structs;
    std::vector<Global> globals;
    std::map<std::string, Function> functions;
};

std::vector<std::string> preprocess(const std::string &source);
Program parse_program(const std::vector<std::string> &tokens);

}

#endif
