// Code generation for the small HLSL compiler: Direct3D 9 shader bytecode for vs_3_0, ps_3_0 and ps_2_0.
#include "hlsl_internal.h"
#include "hlsl_compile.h"

#include <algorithm>
#include <cmath>
#include <cstring>
#include <limits>
#include <map>
#include <memory>
#include <set>
#include <stdexcept>
#include <string>
#include <vector>

namespace hlsl {
namespace {

constexpr int OP_MOV = 1, OP_ADD = 2, OP_SUB = 3, OP_MUL = 5, OP_RCP = 6, OP_MIN = 10, OP_MAX = 11,
    OP_SLT = 12, OP_SGE = 13, OP_LRP = 18, OP_FRC = 19, OP_DCL = 31, OP_ABS = 35, OP_REP = 38, OP_ENDREP = 39,
    OP_IFC = 41, OP_ELSE = 42, OP_ENDIF = 43, OP_BREAK = 44, OP_DEFI = 48, OP_TEXLD = 66, OP_CND = 80,
    OP_DEF = 81, OP_TEXLDD = 93, OP_TEXLDL = 95;

int semantic_usage(const std::string &s)
{
    if (s == "POSITION") return 0;
    if (s == "BLENDWEIGHT") return 1;
    if (s == "BLENDINDICES") return 2;
    if (s == "NORMAL") return 3;
    if (s == "PSIZE") return 4;
    if (s == "TEXCOORD") return 5;
    if (s == "TANGENT") return 6;
    if (s == "BINORMAL") return 7;
    if (s == "TESSFACTOR") return 8;
    if (s == "POSITIONT") return 9;
    if (s == "COLOR") return 10;
    if (s == "FOG") return 11;
    if (s == "DEPTH") return 12;
    if (s == "SAMPLE") return 13;
    throw std::runtime_error("shader: unknown semantic " + s);
}
int swiz_index(char c)
{
    switch (c) {
    case 'x': case 'r': return 0;
    case 'y': case 'g': return 1;
    case 'z': case 'b': return 2;
    case 'w': case 'a': return 3;
    default: throw std::runtime_error(std::string("shader: bad swizzle .") + c);
    }
}
uint32_t float_bits(float f) { uint32_t u; std::memcpy(&u, &f, 4); return u; }
struct ConstEntry { int reg = 0; float v[4] = {0, 0, 0, 0}; };
struct Dcl { int reg_type = 0, reg_index = 0, usage = 0, usage_index = 0, texture_type = 0; };
struct Src {
    bool fixed = false;
    int reg_type = 0, reg_index = 0, vreg = -1;
    uint8_t swiz[4] = {0, 1, 2, 3};
    uint8_t mod = 0;
};
struct Dst {
    bool fixed = false;
    int reg_type = 0, reg_index = 0, vreg = -1;
    uint8_t mask = 0xF;
};
struct IR {
    int opcode = 0, ctrl = 0;
    bool has_dst = false;
    Dst dst;
    std::vector<Src> src;
};
struct Val {
    Type type;
    bool fixed = false;
    int reg_type = 3, reg_index = 0, vreg = -1;
    uint8_t swiz[4] = {0, 1, 2, 3};
    uint8_t mod = 0;
};
struct Storage {
    Type type;
    bool sampler = false;
    int sampler_index = 0;
    bool fixed = false;
    int reg_type = 0, reg_index = 0, vreg = -1;
    std::map<std::string, std::shared_ptr<Storage>> fields;
};
using StoragePtr = std::shared_ptr<Storage>;

struct InlineCtx {
    bool inline_function = true;
    int result_vreg = -1;
    int returned_vreg = -1;
    int loop_depth = 0;
    Type result_type;
};

struct LValue {
    Type type;
    bool fixed = false;
    int reg_type = 0, reg_index = 0, vreg = -1;
    int map[4] = {0, 1, 2, 3}; // lvalue component i is register component map[i]
};

bool same_float(float a, float b) { return float_bits(a) == float_bits(b); }

bool const_value(const Expr *e, float &out)
{
    if (!e) return false;
    if (e->kind == Expr::Literal) {
        if (e->text == "true" || e->text == "false") return false;
        out = e->is_int ? (float)e->int_value : e->number;
        return true;
    }
    if (e->kind == Expr::Unary && (e->text == "-" || e->text == "+") && e->args.size() == 1) {
        float v;
        if (!const_value(e->args[0].get(), v)) return false;
        out = e->text == "-" ? -v : v;
        return true;
    }
    if (e->kind == Expr::Binary && e->args.size() == 2) {
        float a, b;
        if (!const_value(e->args[0].get(), a) || !const_value(e->args[1].get(), b)) return false;
        if (e->text == "+") out = a + b;
        else if (e->text == "-") out = a - b;
        else if (e->text == "*") out = a * b;
        else if (e->text == "/") { if (b == 0) return false; out = a / b; }
        else return false;
        return true;
    }
    return false;
}

bool may_return(const Stmt *s)
{
    if (!s) return false;
    if (s->kind == Stmt::Return) return true;
    if (s->kind == Stmt::If) return may_return(s->then_part.get()) || may_return(s->else_part.get());
    if (s->kind == Stmt::For) return may_return(s->then_part.get());
    if (s->kind == Stmt::Block) {
        for (auto &child : s->list) if (may_return(child.get())) return true;
    }
    return false;
}

struct Env {
    std::vector<std::map<std::string, StoragePtr>> scopes;
    void push() { scopes.emplace_back(); }
    void pop() { scopes.pop_back(); }
    void declare(const std::string &name, const StoragePtr &s) { scopes.back()[name] = s; }
};

struct Compiler {
    const Program *program = nullptr;
    std::vector<IR> code;
    std::vector<Dcl> dcls;
    std::vector<ConstEntry> constants;
    std::vector<std::pair<int, int>> int_defs;
    std::set<int> reserved_const;
    int next_const = 0;
    int max_const = 224;
    int vreg_count = 0;
    int inline_depth = 0;
    bool is_vs = false, ps2 = false, ps3 = false;
    bool vs3 = false;
    bool has_sampler_dcl = false;
    bool has_entry = false;
    Type entry_ret_type;
    std::vector<StoragePtr> entry_ret_fields;

    int new_vreg() { return vreg_count++; }
    void add_dcl(int reg_type, int reg_index, int usage = 0, int usage_index = 0, int texture_type = 0)
    {
        dcls.push_back({reg_type, reg_index, usage, usage_index, texture_type});
    }
    int alloc_const_reg()
    {
        while (next_const >= 0 && reserved_const.count(next_const)) --next_const;
        if (next_const < 0) throw std::runtime_error("shader: no room for a constant");
        return next_const--;
    }
    Val literal(float value)
    {
        for (const ConstEntry &c : constants) {
            if (same_float(c.v[0], value) && same_float(c.v[1], value) && same_float(c.v[2], value) && same_float(c.v[3], value)) {
                Val v; v.type = scalar_type(1); v.fixed = true; v.reg_type = 2; v.reg_index = c.reg;
                return v;
            }
        }
        ConstEntry c;
        c.reg = alloc_const_reg();
        c.v[0] = c.v[1] = c.v[2] = c.v[3] = value;
        constants.push_back(c);
        Val v; v.type = scalar_type(1); v.fixed = true; v.reg_type = 2; v.reg_index = c.reg;
        return v;
    }
    Val bool_literal(bool value) { Val v = literal(value ? 1.0f : 0.0f); v.type = bool_type(); return v; }
    Val vector_literal(const std::vector<float> &values)
    {
        for (const ConstEntry &c : constants) {
            bool same = true;
            for (int i = 0; i < 4; ++i) if (!same_float(c.v[i], i < (int)values.size() ? values[i] : 0.0f)) { same = false; break; }
            if (same) { Val v; v.type = scalar_type((int)values.size()); v.fixed = true; v.reg_type = 2; v.reg_index = c.reg; return v; }
        }
        ConstEntry c;
        c.reg = alloc_const_reg();
        for (int i = 0; i < 4; ++i) c.v[i] = i < (int)values.size() ? values[i] : 0.0f;
        constants.push_back(c);
        Val v; v.type = scalar_type((int)values.size()); v.fixed = true; v.reg_type = 2; v.reg_index = c.reg;
        return v;
    }
    Val fixed_val(Type type, int reg_type, int reg_index)
    {
        Val v; v.type = type; v.fixed = true; v.reg_type = reg_type; v.reg_index = reg_index;
        return v;
    }
    Val vreg_val(Type type, int vreg)
    {
        Val v; v.type = type; v.fixed = false; v.vreg = vreg;
        return v;
    }
    Src make_src(const Val &v, int result_comps)
    {
        Src s;
        s.fixed = v.fixed; s.reg_type = v.reg_type; s.reg_index = v.reg_index; s.vreg = v.vreg;
        s.mod = v.mod;
        if (v.type.comps == 1) {
            uint8_t c = v.swiz[0];
            for (int i = 0; i < 4; ++i) s.swiz[i] = c;
        } else {
            if (v.type.comps != result_comps && result_comps > 1)
                throw std::runtime_error("shader: vector size mismatch");
            for (int i = 0; i < 4; ++i) s.swiz[i] = v.swiz[i];
        }
        return s;
    }
    Src coord_src(const Val &v)
    {
        Src s = make_src(v, v.type.comps);
        for (int i = v.type.comps; i < 4; ++i) s.swiz[i] = 0;
        return s;
    }
    Dst dst_for(const LValue &lv, uint8_t mask)
    {
        Dst d; d.fixed = lv.fixed; d.reg_type = lv.reg_type; d.reg_index = lv.reg_index; d.vreg = lv.vreg; d.mask = mask;
        return d;
    }
    void emit_op(int opcode, Dst dst, std::vector<Src> src, int ctrl = 0)
    {
        IR ins; ins.opcode = opcode; ins.ctrl = ctrl; ins.has_dst = true; ins.dst = dst; ins.src = std::move(src);
        code.push_back(std::move(ins));
    }
    void emit_plain(int opcode, int ctrl = 0) { IR ins; ins.opcode = opcode; ins.ctrl = ctrl; code.push_back(ins); }

    std::map<std::string, StoragePtr> globals;

    StoragePtr lookup(Env &env, const std::string &name)
    {
        for (auto it = env.scopes.rbegin(); it != env.scopes.rend(); ++it) {
            auto found = it->find(name);
            if (found != it->end()) return found->second;
        }
        auto found = globals.find(name);
        if (found != globals.end()) return found->second;
        throw std::runtime_error("shader: unknown variable " + name);
    }
    bool storage_expr(const Expr *e, Env &env, StoragePtr &out)
    {
        if (!e) return false;
        if (e->kind == Expr::Ident) {
            try { out = lookup(env, e->text); return true; } catch (...) { return false; }
        }
        if (e->kind == Expr::Field && e->args.size() == 1) {
            StoragePtr base;
            if (!storage_expr(e->args[0].get(), env, base)) return false;
            if (!base->type.is_struct()) return false;
            auto field = base->fields.find(e->text);
            if (field == base->fields.end()) throw std::runtime_error("shader: no field " + e->text);
            out = field->second;
            return true;
        }
        return false;
    }
    Val read_storage(const StoragePtr &s)
    {
        if (s->sampler) throw std::runtime_error("shader: sampler used as a value");
        if (s->type.is_struct()) throw std::runtime_error("shader: struct used as a value");
        if (s->fixed) return fixed_val(s->type, s->reg_type, s->reg_index);
        return vreg_val(s->type, s->vreg);
    }
    Val apply_swizzle(const Val &base, const std::string &text)
    {
        if (base.type.is_struct() || base.type.kind == Type::Sampler) throw std::runtime_error("shader: bad swizzle");
        if (text.empty() || text.size() > 4) throw std::runtime_error("shader: bad swizzle");
        Val v = base;
        v.type = scalar_type((int)text.size());
        uint8_t old[4]; std::memcpy(old, base.swiz, 4);
        for (int i = 0; i < 4; ++i) {
            if (i < (int)text.size()) {
                int idx = swiz_index(text[i]);
                if (idx >= base.type.comps) throw std::runtime_error("shader: swizzle outside vector");
                v.swiz[i] = old[idx];
            } else v.swiz[i] = (uint8_t)i;
        }
        return v;
    }
    Src scalar_at(const Val &v, int component)
    {
        Src s; s.fixed = v.fixed; s.reg_type = v.reg_type; s.reg_index = v.reg_index; s.vreg = v.vreg; s.mod = v.mod;
        uint8_t c = v.swiz[component];
        for (int i = 0; i < 4; ++i) s.swiz[i] = c;
        return s;
    }
    void store_scalar(int vreg, int component, const Val &value)
    {
        Dst d; d.fixed = false; d.vreg = vreg; d.mask = (uint8_t)(1u << component);
        Src s = scalar_at(value, 0);
        emit_op(OP_MOV, d, {s});
    }
    LValue storage_lvalue(const StoragePtr &s)
    {
        if (s->sampler || s->type.is_struct() || s->type.kind == Type::Void)
            throw std::runtime_error("shader: value cannot be assigned");
        if (s->fixed && s->reg_type != 6 && s->reg_type != 8 && s->reg_type != 0)
            throw std::runtime_error("shader: read-only value assigned");
        LValue lv; lv.type = s->type; lv.fixed = s->fixed; lv.reg_type = s->reg_type; lv.reg_index = s->reg_index; lv.vreg = s->vreg;
        for (int i = 0; i < 4; ++i) lv.map[i] = i;
        return lv;
    }
    LValue make_lvalue(const Expr *e, Env &env)
    {
        StoragePtr s;
        if (storage_expr(e, env, s)) return storage_lvalue(s);
        if (e->kind != Expr::Field || e->args.size() != 1) throw std::runtime_error("shader: expression is not assignable");
        LValue base = make_lvalue(e->args[0].get(), env);
        if (base.type.is_struct()) throw std::runtime_error("shader: unknown struct field");
        std::string sw = e->text;
        if (sw.empty() || sw.size() > 4) throw std::runtime_error("shader: bad assignment swizzle");
        LValue out = base;
        int oldmap[4]; std::memcpy(oldmap, base.map, sizeof oldmap);
        out.type = scalar_type((int)sw.size());
        for (int i = 0; i < (int)sw.size(); ++i) {
            int idx = swiz_index(sw[i]);
            if (idx >= base.type.comps) throw std::runtime_error("shader: assignment swizzle outside vector");
            out.map[i] = oldmap[idx];
        }
        return out;
    }
    void store_lvalue(const LValue &lv, const Val &rhs)
    {
        if (lv.type.kind != Type::Float && lv.type.kind != Type::Bool && lv.type.kind != Type::Int)
            throw std::runtime_error("shader: unsupported assignment type");
        int n = lv.type.comps;
        if (rhs.type.comps != n && rhs.type.comps != 1) throw std::runtime_error("shader: vector assignment size mismatch");
        Dst d; d.fixed = lv.fixed; d.reg_type = lv.reg_type; d.reg_index = lv.reg_index; d.vreg = lv.vreg; d.mask = 0;
        Src s; s.fixed = rhs.fixed; s.reg_type = rhs.reg_type; s.reg_index = rhs.reg_index; s.vreg = rhs.vreg; s.mod = rhs.mod;
        for (int i = 0; i < 4; ++i) s.swiz[i] = 0;
        for (int i = 0; i < n; ++i) {
            int pos = lv.map[i];
            int src_comp = rhs.type.comps == 1 ? 0 : i;
            uint8_t sw = rhs.swiz[src_comp];
            s.swiz[pos] = sw;
            d.mask |= (uint8_t)(1u << pos);
        }
        for (int pos = 0; pos < 4; ++pos) if (!(d.mask & (1u << pos))) s.swiz[pos] = 0;
        emit_op(OP_MOV, d, {s});
    }
    Val binary_value(const std::string &op, Val a, Val b)
    {
        int comps = std::max(a.type.comps, b.type.comps);
        if ((a.type.comps != comps && a.type.comps != 1) || (b.type.comps != comps && b.type.comps != 1))
            throw std::runtime_error("shader: vector operation size mismatch");
        if (op == "&&" || op == "||") {
            int c = std::max(a.type.comps, b.type.comps);
            int v = new_vreg();
            Dst d; d.fixed = false; d.vreg = v; d.mask = (uint8_t)((1u << c) - 1);
            emit_op(op == "&&" ? OP_MIN : OP_MAX, d, {make_src(a, c), make_src(b, c)});
            Type t = bool_type(); t.comps = c;
            return vreg_val(t, v);
        }
        if (op == "==" || op == "!=") {
            int c = std::max(a.type.comps, b.type.comps);
            int dv = new_vreg(), av = new_vreg(), cv = new_vreg();
            Dst dd; dd.fixed = false; dd.vreg = dv; dd.mask = (uint8_t)((1u << c) - 1);
            emit_op(OP_SUB, dd, {make_src(a, c), make_src(b, c)});
            Val diff = vreg_val(scalar_type(c), dv);
            Dst ad; ad.fixed = false; ad.vreg = av; ad.mask = (uint8_t)((1u << c) - 1);
            emit_op(OP_ABS, ad, {make_src(diff, c)});
            Val adiff = vreg_val(scalar_type(c), av);
            Val half = literal(0.5f);
            Dst cd; cd.fixed = false; cd.vreg = cv; cd.mask = (uint8_t)((1u << c) - 1);
            emit_op(op == "==" ? OP_SLT : OP_SGE, cd, {make_src(adiff, c), make_src(half, c)});
            Type t = bool_type(); t.comps = c;
            return vreg_val(t, cv);
        }
        if (op == "+" || op == "-" || op == "*") {
            int v = new_vreg();
            Dst d; d.fixed = false; d.vreg = v; d.mask = (uint8_t)((1u << comps) - 1);
            int opcode = op == "+" ? OP_ADD : op == "-" ? OP_SUB : OP_MUL;
            emit_op(opcode, d, {make_src(a, comps), make_src(b, comps)});
            return vreg_val(scalar_type(comps), v);
        }
        if (op == "/") {
            int rv = new_vreg();
            Dst rd; rd.fixed = false; rd.vreg = rv; rd.mask = (uint8_t)((1u << comps) - 1);
            emit_op(OP_RCP, rd, {make_src(b, comps)});
            Val rcp = vreg_val(scalar_type(comps), rv);
            int mv = new_vreg();
            Dst md; md.fixed = false; md.vreg = mv; md.mask = (uint8_t)((1u << comps) - 1);
            emit_op(OP_MUL, md, {make_src(a, comps), make_src(rcp, comps)});
            return vreg_val(scalar_type(comps), mv);
        }
        if (op == "<" || op == ">" || op == "<=" || op == ">=") {
            int v = new_vreg();
            Dst d; d.fixed = false; d.vreg = v; d.mask = (uint8_t)((1u << comps) - 1);
            if (op == "<") emit_op(OP_SLT, d, {make_src(a, comps), make_src(b, comps)});
            else if (op == ">") emit_op(OP_SLT, d, {make_src(b, comps), make_src(a, comps)});
            else if (op == ">=") emit_op(OP_SGE, d, {make_src(a, comps), make_src(b, comps)});
            else emit_op(OP_SGE, d, {make_src(b, comps), make_src(a, comps)});
            Type t = bool_type(); t.comps = comps;
            return vreg_val(t, v);
        }
        throw std::runtime_error("shader: unsupported operator " + op);
    }
    Val eval_expr(const Expr *e, Env &env)
    {
        if (!e) throw std::runtime_error("shader: missing expression");
        float constant = 0;
        if (const_value(e, constant)) return literal(constant);
        switch (e->kind) {
        case Expr::Literal:
            if (e->text == "true" || e->text == "false") return bool_literal(e->text == "true");
            return literal(e->number);
        case Expr::Ident: {
            StoragePtr s = lookup(env, e->text);
            return read_storage(s);
        }
        case Expr::Field: {
            StoragePtr s;
            if (storage_expr(e, env, s)) {
                if (s->type.is_struct()) {
                    // A field of a struct is only read by selecting one of its vector fields.
                    StoragePtr base;
                    if (storage_expr(e->args[0].get(), env, base) && base->type.is_struct()) {
                        auto found = base->fields.find(e->text);
                        if (found != base->fields.end()) return read_storage(found->second);
                    }
                }
                return read_storage(s);
            }
            Val base = eval_expr(e->args[0].get(), env);
            return apply_swizzle(base, e->text);
        }
        case Expr::Call:
            return eval_call(e, env);
        case Expr::Unary: {
            Val v = eval_expr(e->args[0].get(), env);
            if (e->text == "-") {
                if (v.mod == 0) v.mod = 1;
                else if (v.mod == 1) v.mod = 0;
                else throw std::runtime_error("shader: cannot negate modified value");
                return v;
            }
            if (e->text == "+") return v;
            if (e->text == "!") {
                int r = new_vreg();
                Dst d; d.fixed = false; d.vreg = r; d.mask = 1;
                Val half = literal(0.5f);
                emit_op(OP_SLT, d, {make_src(v, 1), make_src(half, 1)});
                return vreg_val(bool_type(), r);
            }
            throw std::runtime_error("shader: unsupported unary operator " + e->text);
        }
        case Expr::Binary: {
            Val a = eval_expr(e->args[0].get(), env);
            Val b = eval_expr(e->args[1].get(), env);
            return binary_value(e->text, a, b);
        }
        case Expr::Ternary: {
            Val cond = eval_expr(e->args[0].get(), env);
            Val a = eval_expr(e->args[1].get(), env);
            Val b = eval_expr(e->args[2].get(), env);
            int c = std::max(a.type.comps, b.type.comps);
            int v = new_vreg();
            Dst d; d.fixed = false; d.vreg = v; d.mask = (uint8_t)((1u << c) - 1);
            emit_op(OP_CND, d, {make_src(cond, c), make_src(a, c), make_src(b, c)});
            return vreg_val(scalar_type(c), v);
        }
        case Expr::InitList:
            throw std::runtime_error("shader: initializer list outside a declaration");
        }
        throw std::runtime_error("shader: bad expression");
    }
    int sampler_index_of(const Expr *e, Env &env)
    {
        StoragePtr s;
        if (e->kind != Expr::Ident || !storage_expr(e, env, s) || !s->sampler)
            throw std::runtime_error("shader: sampler expected");
        return s->sampler_index;
    }
    Val constructor_value(const std::string &name, const std::vector<std::shared_ptr<Expr>> &args, Env &env)
    {
        int comps = name == "float" ? 1 : name == "float2" ? 2 : name == "float3" ? 3 : 4;
        std::vector<Val> flat;
        for (const auto &arg : args) {
            Val v = eval_expr(arg.get(), env);
            for (int i = 0; i < v.type.comps; ++i) {
                Val one = v; one.type = scalar_type(1); one.swiz[0] = v.swiz[i];
                flat.push_back(one);
            }
        }
        if ((int)flat.size() != comps) throw std::runtime_error("shader: constructor size mismatch");
        bool all_constant = true;
        for (const auto &arg : args) { float f; if (!const_value(arg.get(), f)) { all_constant = false; break; } }
        if (all_constant) {
            std::vector<float> values;
            for (int i = 0; i < comps; ++i) { float f; const_value(args[i].get(), f); values.push_back(f); }
            return vector_literal(values);
        }
        bool broadcast = true;
        for (int i = 1; i < comps; ++i) {
            if (flat[i].fixed != flat[0].fixed || flat[i].vreg != flat[0].vreg || flat[i].reg_type != flat[0].reg_type ||
                flat[i].reg_index != flat[0].reg_index || flat[i].swiz[0] != flat[0].swiz[0] || flat[i].mod != flat[0].mod) { broadcast = false; break; }
        }
        if (broadcast && comps > 1) {
            Val v = flat[0]; v.type = scalar_type(comps);
            for (int i = 0; i < comps; ++i) v.swiz[i] = flat[0].swiz[0];
            return v;
        }
        int v = new_vreg();
        for (int i = 0; i < comps; ++i) store_scalar(v, i, flat[i]);
        return vreg_val(scalar_type(comps), v);
    }
    Val eval_init(const Expr *e, const Type &type, Env &env)
    {
        if (e->kind == Expr::InitList) {
            std::vector<Val> flat;
            for (const auto &arg : e->args) {
                Val v = eval_expr(arg.get(), env);
                for (int i = 0; i < v.type.comps; ++i) {
                    Val one = v; one.type = scalar_type(1); one.swiz[0] = v.swiz[i];
                    flat.push_back(one);
                }
            }
            if ((int)flat.size() != type.comps) throw std::runtime_error("shader: initializer size mismatch");
            bool all_constant = true;
            std::vector<float> values;
            for (const auto &arg : e->args) { float f; if (!const_value(arg.get(), f)) { all_constant = false; break; } values.push_back(f); }
            if (all_constant && (int)values.size() == type.comps) return vector_literal(values);
            int v = new_vreg();
            for (int i = 0; i < type.comps; ++i) store_scalar(v, i, flat[i]);
            Val out = vreg_val(type, v);
            return out;
        }
        return eval_expr(e, env);
    }
    Val eval_call(const Expr *e, Env &env)
    {
        const std::string &name = e->text;
        if (name == "float" || name == "float2" || name == "float3" || name == "float4")
            return constructor_value(name, e->args, env);
        if (name == "tex2D" || name == "tex2Dlod" || name == "tex2Dgrad") {
            if (e->args.size() < 2) throw std::runtime_error("shader: texture call needs a sampler");
            int sampler = sampler_index_of(e->args[0].get(), env);
            Val coord = eval_expr(e->args[1].get(), env);
            int v = new_vreg();
            Dst d; d.fixed = false; d.vreg = v; d.mask = 0xF;
            Src ss; ss.fixed = true; ss.reg_type = 10; ss.reg_index = sampler;
            if (name == "tex2Dlod") {
                if (coord.type.comps != 4) throw std::runtime_error("shader: tex2Dlod needs four coordinates");
                emit_op(OP_TEXLDL, d, {coord_src(coord), ss});
            } else if (name == "tex2Dgrad") {
                if (e->args.size() != 4) throw std::runtime_error("shader: tex2Dgrad needs gradients");
                Val dx = eval_expr(e->args[2].get(), env), dy = eval_expr(e->args[3].get(), env);
                emit_op(OP_TEXLDD, d, {coord_src(coord), ss, coord_src(dx), coord_src(dy)});
            } else {
                emit_op(OP_TEXLD, d, {coord_src(coord), ss});
            }
            return vreg_val(scalar_type(4), v);
        }
        if (name == "min" || name == "max") {
            if (e->args.size() != 2) throw std::runtime_error("shader: min/max need two arguments");
            Val a = eval_expr(e->args[0].get(), env), b = eval_expr(e->args[1].get(), env);
            int comps = std::max(a.type.comps, b.type.comps);
            int v = new_vreg();
            Dst d; d.fixed = false; d.vreg = v; d.mask = (uint8_t)((1u << comps) - 1);
            emit_op(name == "min" ? OP_MIN : OP_MAX, d, {make_src(a, comps), make_src(b, comps)});
            return vreg_val(scalar_type(comps), v);
        }
        if (name == "abs" || name == "frac") {
            if (e->args.size() != 1) throw std::runtime_error("shader: function needs one argument");
            Val a = eval_expr(e->args[0].get(), env);
            int v = new_vreg();
            Dst d; d.fixed = false; d.vreg = v; d.mask = (uint8_t)((1u << a.type.comps) - 1);
            emit_op(name == "abs" ? OP_ABS : OP_FRC, d, {make_src(a, a.type.comps)});
            return vreg_val(scalar_type(a.type.comps), v);
        }
        if (name == "lerp") {
            if (e->args.size() != 3) throw std::runtime_error("shader: lerp needs three arguments");
            Val a = eval_expr(e->args[0].get(), env), b = eval_expr(e->args[1].get(), env), t = eval_expr(e->args[2].get(), env);
            int comps = std::max(a.type.comps, std::max(b.type.comps, t.type.comps));
            int v = new_vreg();
            Dst d; d.fixed = false; d.vreg = v; d.mask = (uint8_t)((1u << comps) - 1);
            // lrp dst, t, b, a computes t * (b - a) + a.
            emit_op(OP_LRP, d, {make_src(t, comps), make_src(b, comps), make_src(a, comps)});
            return vreg_val(scalar_type(comps), v);
        }
        auto found = program->functions.find(name);
        if (found == program->functions.end()) throw std::runtime_error("shader: unknown function " + name);
        if (++inline_depth > 32) throw std::runtime_error("shader: function calls are too deep");
        const Function &fn = found->second;
        if (fn.ret.is_struct() || fn.ret.kind == Type::Void || fn.ret.kind == Type::Sampler)
            throw std::runtime_error("shader: function return type cannot be inlined");
        if (fn.params.size() != e->args.size()) throw std::runtime_error("shader: wrong number of arguments to " + name);
        Env call_env;
        call_env.push();
        for (size_t i = 0; i < fn.params.size(); ++i) {
            const Param &param = fn.params[i];
            if (param.type.kind == Type::Sampler) {
                auto s = std::make_shared<Storage>();
                s->type = sampler_type(); s->sampler = true; s->sampler_index = sampler_index_of(e->args[i].get(), env);
                call_env.declare(param.name, s);
            } else {
                Val arg = eval_expr(e->args[i].get(), env);
                auto s = std::make_shared<Storage>();
                s->type = param.type; s->vreg = new_vreg();
                LValue lv = storage_lvalue(s);
                store_lvalue(lv, arg);
                call_env.declare(param.name, s);
            }
        }
        auto result = std::make_shared<Storage>();
        result->type = fn.ret;
        result->vreg = new_vreg();
        Val zero = literal(0.0f);
        int returned = new_vreg();
        Dst rd; rd.fixed = false; rd.vreg = returned; rd.mask = 1;
        emit_op(OP_MOV, rd, {make_src(zero, 1)});
        InlineCtx ctx;
        ctx.inline_function = true; ctx.result_vreg = result->vreg; ctx.returned_vreg = returned; ctx.result_type = fn.ret;
        compile_stmt(fn.body.get(), call_env, &ctx);
        --inline_depth;
        return vreg_val(fn.ret, result->vreg);
    }
    void compile_stmt_list(const std::vector<std::shared_ptr<Stmt>> &list, Env &env, InlineCtx *ctx)
    {
        bool guard = false;
        for (const auto &s : list) {
            bool wrap = guard && ctx && ctx->inline_function;
            if (wrap) {
                int idx = (int)code.size();
                (void)idx;
                // if (returned < 0.5) { ... }
                Src rs; rs.fixed = false; rs.vreg = ctx->returned_vreg; rs.swiz[0] = 0;
                Val half = literal(0.5f);
                emit_plain(OP_IFC, 4); // eLessThan
                code.back().src.push_back(rs);
                code.back().src.push_back(make_src(half, 1));
            }
            compile_stmt(s.get(), env, ctx);
            if (wrap) emit_plain(OP_ENDIF);
            if (ctx && ctx->inline_function && may_return(s.get())) guard = true;
        }
    }
    void store_entry_return(const Expr *e, Env &env, const Type &ret_type, const std::vector<StoragePtr> &ret_fields)
    {
        if (ret_type.is_struct()) {
            StoragePtr s;
            if (!storage_expr(e, env, s) || !s->type.is_struct())
                throw std::runtime_error("shader: entry point must return its output struct");
            for (size_t i = 0; i < ret_fields.size(); ++i) {
                const Field &field = program->structs.at(ret_type.name).fields[i];
                auto found = s->fields.find(field.name);
                if (found == s->fields.end()) throw std::runtime_error("shader: output struct field missing");
                Val val = read_storage(found->second);
                if (val.type.comps != field.type.comps) throw std::runtime_error("shader: output field size mismatch");
                LValue lv = storage_lvalue(ret_fields[i]);
                store_lvalue(lv, val);
            }
            return;
        }
        Val val = eval_expr(e, env);
        if (val.type.comps == 1 && ret_type.comps > 1) {
            int v = new_vreg();
            for (int i = 0; i < ret_type.comps; ++i) store_scalar(v, i, val);
            val = vreg_val(scalar_type(ret_type.comps), v);
        }
        if (val.type.comps != ret_type.comps) throw std::runtime_error("shader: return value size mismatch");
        LValue lv = storage_lvalue(ret_fields[0]);
        store_lvalue(lv, val);
    }
    void compile_stmt(const Stmt *s, Env &env, InlineCtx *ctx)
    {
        if (!s) return;
        switch (s->kind) {
        case Stmt::Block:
            env.push();
            compile_stmt_list(s->list, env, ctx);
            env.pop();
            break;
        case Stmt::Var: {
            auto storage = std::make_shared<Storage>();
            storage->type = s->type;
            if (s->type.is_struct()) {
                storage->type = struct_type(s->type.name);
                const StructDef &def = program->structs.at(s->type.name);
                for (const Field &f : def.fields) {
                    auto field = std::make_shared<Storage>();
                    field->type = f.type;
                    if (f.type.is_struct()) throw std::runtime_error("shader: nested structs are not supported");
                    field->vreg = new_vreg();
                    storage->fields[f.name] = field;
                }
            } else if (s->type.kind == Type::Sampler) {
                throw std::runtime_error("shader: local samplers are not supported");
            } else {
                storage->vreg = new_vreg();
                if (s->expr) {
                    Val val = eval_init(s->expr.get(), s->type, env);
                    store_lvalue(storage_lvalue(storage), val);
                }
            }
            env.declare(s->name, storage);
            break;
        }
        case Stmt::Assign: {
            LValue lv = make_lvalue(s->expr.get(), env);
            if (s->op == "=") {
                Val val = eval_init(s->init.get(), lv.type, env);
                store_lvalue(lv, val);
            } else {
                Val current = eval_expr(s->expr.get(), env);
                Val rhs = eval_expr(s->init.get(), env);
                std::string op = s->op.substr(0, 1);
                if (op == "/") op = "/";
                Val result = binary_value(op, current, rhs);
                store_lvalue(lv, result);
            }
            break;
        }
        case Stmt::ExprStmt:
            (void)eval_expr(s->expr.get(), env);
            break;
        case Stmt::Return:
            if (ctx && ctx->inline_function) {
                Val val = eval_expr(s->expr.get(), env);
                LValue lv;
                lv.type = ctx->result_type; lv.fixed = false; lv.vreg = ctx->result_vreg;
                store_lvalue(lv, val);
                Val one = literal(1.0f), zero = literal(0.0f);
                (void)zero;
                Dst d; d.fixed = false; d.vreg = ctx->returned_vreg; d.mask = 1;
                emit_op(OP_MOV, d, {make_src(one, 1)});
                if (ctx->loop_depth > 0) emit_plain(OP_BREAK);
            } else if (has_entry) {
                store_entry_return(s->expr.get(), env, entry_ret_type, entry_ret_fields);
            } else {
                throw std::runtime_error("shader: return outside a function");
            }
            break;
        case Stmt::If: {
            Val cond = eval_expr(s->cond.get(), env);
            if (cond.type.comps != 1) throw std::runtime_error("shader: if condition must be scalar");
            Val half = literal(0.5f);
            IR ins; ins.opcode = OP_IFC; ins.ctrl = 1; // eGreaterThan
            ins.src.push_back(make_src(cond, 1));
            ins.src.push_back(make_src(half, 1));
            code.push_back(ins);
            compile_stmt(s->then_part.get(), env, ctx);
            if (s->else_part) { emit_plain(OP_ELSE); compile_stmt(s->else_part.get(), env, ctx); }
            emit_plain(OP_ENDIF);
            break;
        }
        case Stmt::For: {
            if (!s->cond || s->cond->kind != Expr::Binary || s->cond->args.size() != 2)
                throw std::runtime_error("shader: unsupported for loop condition");
            const Expr *lhs = s->cond->args[0].get();
            if (lhs->kind != Expr::Ident || lhs->text != s->for_var)
                throw std::runtime_error("shader: unsupported for loop condition");
            float limit;
            if (!const_value(s->cond->args[1].get(), limit) || limit < 1 || limit > 255)
                throw std::runtime_error("shader: for loop must have a constant bound");
            int count = (int)(s->cond->text == "<=" ? limit + 1 : limit);
            if (s->cond->text != "<" && s->cond->text != "<=") throw std::runtime_error("shader: unsupported for condition");
            int reg = (int)int_defs.size();
            int_defs.push_back({reg, count});
            IR rep; rep.opcode = OP_REP; rep.ctrl = 0;
            Src is; is.fixed = true; is.reg_type = 7; is.reg_index = reg;
            rep.src.push_back(is);
            code.push_back(rep);
            int saved_depth = ctx ? ctx->loop_depth : 0;
            if (ctx) ctx->loop_depth++;
            compile_stmt(s->then_part.get(), env, ctx);
            if (ctx) ctx->loop_depth = saved_depth;
            emit_plain(OP_ENDREP);
            break;
        }
        case Stmt::Break:
            if (!ctx || ctx->loop_depth == 0) throw std::runtime_error("shader: break outside a loop");
            emit_plain(OP_BREAK);
            break;
        }
    }

    void allocate_registers(std::vector<int> &alloc)
    {
        std::vector<int> first(vreg_count, std::numeric_limits<int>::max()), last(vreg_count, -1);
        auto touch = [&](bool fixed, int vreg, int pos) {
            if (fixed || vreg < 0) return;
            if (pos < first[vreg]) first[vreg] = pos;
            if (pos > last[vreg]) last[vreg] = pos;
        };
        for (int i = 0; i < (int)code.size(); ++i) {
            const IR &ins = code[i];
            if (ins.has_dst) touch(ins.dst.fixed, ins.dst.vreg, i);
            for (const Src &s : ins.src) touch(s.fixed, s.vreg, i);
        }
        struct Live { int vreg, start, end; };
        std::vector<Live> live;
        for (int i = 0; i < vreg_count; ++i) if (last[i] >= 0) live.push_back({i, first[i], last[i]});
        std::sort(live.begin(), live.end(), [](const Live &a, const Live &b) {
            return a.start != b.start ? a.start < b.start : a.end < b.end;
        });
        int first_reg = 0;
        int last_reg = ps2 ? 15 : 31;
        std::vector<int> free_regs;
        for (int r = last_reg; r >= first_reg; --r) free_regs.push_back(r);
        std::vector<std::pair<int, int>> active; // end, physical reg
        alloc.assign(vreg_count, -1);
        for (const Live &iv : live) {
            for (size_t i = 0; i < active.size();) {
                if (active[i].first < iv.start) {
                    free_regs.push_back(active[i].second);
                    active.erase(active.begin() + i);
                } else ++i;
            }
            if (free_regs.empty()) throw std::runtime_error("shader: needs more than 32 temporary registers");
            std::sort(free_regs.begin(), free_regs.end());
            int reg = free_regs.front();
            free_regs.erase(free_regs.begin());
            alloc[iv.vreg] = reg;
            active.push_back({iv.end, reg});
        }
    }
    static uint32_t reg_bits(bool fixed, int reg_type, int index, int allocated)
    {
        int type = fixed ? reg_type : 0;
        int idx = fixed ? index : allocated;
        return 0x80000000u | ((uint32_t)(type & 7) << 28) | ((uint32_t)((type >> 3) & 3) << 11) | (uint32_t)(idx & 0x7ff);
    }
    std::vector<uint32_t> encode(uint32_t version)
    {
        std::vector<int> alloc;
        allocate_registers(alloc);
        std::vector<uint32_t> out;
        out.push_back(version);
        for (const Dcl &d : dcls) {
            uint32_t inst = (uint32_t)OP_DCL | (2u << 24);
            uint32_t dcltok = 0x80000000u | (uint32_t)(d.usage & 0xf) | ((uint32_t)(d.usage_index & 0xf) << 16) |
                ((uint32_t)(d.texture_type & 0xf) << 27);
            uint32_t dst = reg_bits(true, d.reg_type, d.reg_index, 0) | (0xFu << 16);
            out.push_back(inst); out.push_back(dcltok); out.push_back(dst);
        }
        for (const ConstEntry &c : constants) {
            out.push_back((uint32_t)OP_DEF | (5u << 24));
            out.push_back(reg_bits(true, 2, c.reg, 0) | (0xFu << 16));
            for (int i = 0; i < 4; ++i) out.push_back(float_bits(c.v[i]));
        }
        for (const auto &d : int_defs) {
            out.push_back((uint32_t)OP_DEFI | (5u << 24));
            out.push_back(reg_bits(true, 7, d.first, 0) | (0xFu << 16));
            out.push_back((uint32_t)d.second); out.push_back(0); out.push_back(1); out.push_back(0);
        }
        for (const IR &ins : code) {
            uint32_t count = (ins.has_dst ? 1u : 0u) + (uint32_t)ins.src.size();
            out.push_back((uint32_t)ins.opcode | (uint32_t)((ins.ctrl & 0xff) << 16) | (count << 24));
            if (ins.has_dst)
                out.push_back(reg_bits(ins.dst.fixed, ins.dst.reg_type, ins.dst.reg_index, ins.dst.vreg >= 0 ? alloc[ins.dst.vreg] : 0) |
                    ((uint32_t)(ins.dst.mask & 0xf) << 16));
            for (const Src &s : ins.src) {
                uint32_t sw = ((uint32_t)(s.swiz[0] & 3)) | ((uint32_t)(s.swiz[1] & 3) << 2) |
                    ((uint32_t)(s.swiz[2] & 3) << 4) | ((uint32_t)(s.swiz[3] & 3) << 6);
                out.push_back(reg_bits(s.fixed, s.reg_type, s.reg_index, s.vreg >= 0 ? alloc[s.vreg] : 0) |
                    (sw << 16) | ((uint32_t)(s.mod & 0xf) << 24));
            }
        }
        out.push_back(0x0000FFFFu);
        return out;
    }
};

bool compile_shader(const char *source, size_t size, const char *entry_name, const char *profile,
    std::vector<uint32_t> &code, std::string &error)
{
    try {
        Program program = parse_program(preprocess(std::string(source, size)));
        Compiler c;
        c.program = &program;
        uint32_t version = 0;
        if (!std::strcmp(profile, "vs_3_0")) { c.is_vs = c.vs3 = true; c.max_const = 256; version = 0xFFFE0300u; }
        else if (!std::strcmp(profile, "ps_3_0")) { c.ps3 = true; c.max_const = 224; version = 0xFFFF0300u; }
        else if (!std::strcmp(profile, "ps_2_0")) { c.ps2 = true; c.max_const = 32; version = 0xFFFF0200u; }
        else throw std::runtime_error(std::string("shader: unsupported profile ") + profile);
        c.next_const = c.max_const - 1;
        for (const Global &g : program.globals) {
            auto s = std::make_shared<Storage>();
            s->type = g.type;
            if (g.type.kind == Type::Sampler) {
                if (g.reg_type != 's') throw std::runtime_error("shader: sampler must use an s register");
                s->sampler = true; s->sampler_index = g.reg_index;
            } else {
                if (g.reg_type != 'c') throw std::runtime_error("shader: constant must use a c register");
                s->fixed = true; s->reg_type = 2; s->reg_index = g.reg_index;
                c.reserved_const.insert(g.reg_index);
            }
            c.globals[g.name] = s;
        }
        auto entry = program.functions.find(entry_name);
        if (entry == program.functions.end()) throw std::runtime_error(std::string("shader: no function ") + entry_name);
        const Function &fn = entry->second;
        Env entry_env;
        entry_env.push();
        int next_input = 0;
        for (const Param &param : fn.params) {
            if (!param.type.is_struct()) throw std::runtime_error("shader: entry point parameters must be structs");
            const StructDef &def = program.structs.at(param.type.name);
            auto storage = std::make_shared<Storage>();
            storage->type = param.type;
            for (const Field &f : def.fields) {
                auto field = std::make_shared<Storage>();
                field->type = f.type; field->fixed = true;
                field->reg_type = c.ps2 ? 3 : 1;
                field->reg_index = next_input++;
                if (next_input > (c.ps2 ? 8 : c.vs3 ? 16 : 10))
                    throw std::runtime_error("shader: too many input registers");
                c.add_dcl(field->reg_type, field->reg_index, semantic_usage(f.semantic), f.semantic_index, 0);
                storage->fields[f.name] = field;
            }
            entry_env.declare(param.name, storage);
        }
        std::vector<StoragePtr> ret_fields;
        if (fn.ret.is_struct()) {
            const StructDef &def = program.structs.at(fn.ret.name);
            int out_index = 0;
            for (const Field &f : def.fields) {
                auto field = std::make_shared<Storage>();
                field->type = f.type; field->fixed = true;
                if (c.vs3) {
                    field->reg_type = 6;
                    field->reg_index = out_index++;
                    if (out_index > 12) throw std::runtime_error("shader: too many output registers");
                    c.add_dcl(6, field->reg_index, semantic_usage(f.semantic), f.semantic_index, 0);
                } else {
                    if (f.semantic != "COLOR") throw std::runtime_error("shader: pixel shader output must be COLOR");
                    field->reg_type = 8;
                    field->reg_index = f.semantic_index;
                }
                ret_fields.push_back(field);
            }
        } else {
            auto field = std::make_shared<Storage>();
            field->type = fn.ret; field->fixed = true;
            field->reg_type = 8;
            field->reg_index = 0;
            ret_fields.push_back(field);
        }
        bool have_samplers = false;
        for (const auto &g : c.globals) {
            if (g.second->sampler) {
                c.add_dcl(10, g.second->sampler_index, 0, 0, 2);
                have_samplers = true;
            }
        }
        (void)have_samplers;
        InlineCtx entry_ctx;
        entry_ctx.inline_function = false;
        c.has_entry = true;
        c.entry_ret_type = fn.ret;
        c.entry_ret_fields = ret_fields;
        c.compile_stmt_list(fn.body->list, entry_env, &entry_ctx);
        code = c.encode(version);
        return true;
    } catch (const std::exception &ex) {
        error = ex.what();
        return false;
    }
}

} // namespace

} // namespace hlsl

bool hlsl_compile(const char *source, size_t size, const char *entry, const char *profile,
    std::vector<uint32_t> &code, std::string &error)
{
    return hlsl::compile_shader(source, size, entry, profile, code, error);
}
